#pragma once
// AIC Boost • independent, read-only preload engine. All sizes in bytes.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace aic {
namespace fs = std::filesystem;
using namespace std;
using U = uint64_t;
using Path = fs::path;
using Clock = chrono::steady_clock;
constexpr U MiB = 1024 * 1024, GiB = 1024 * MiB;
inline string low(string s) {
    for (char &c : s)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    return s;
}
inline string pathKey(const Path &p) {
#ifdef _WIN32
    auto s = p.lexically_normal().native();
    if (!s.empty())
        CharLowerBuffW(&s[0], (DWORD)s.size());
    return Path(s).generic_u8string();
#else
    return p.lexically_normal().generic_u8string();
#endif
}
inline bool below(const Path &r, const Path &f) {
    auto k = pathKey(r);
    if (k.empty())
        return false;
    if (k.back() != '/')
        k += '/';
    return pathKey(f).rfind(k, 0) == 0;
}
inline bool ordinary(const Path &p, [[maybe_unused]] bool ancestor = false) {
#ifdef _WIN32
    auto a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES &&
           !(a & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_SYSTEM |
                  (ancestor ? 0 : FILE_ATTRIBUTE_HIDDEN) | FILE_ATTRIBUTE_OFFLINE |
                  FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
#else
    error_code ec;
    auto st = fs::symlink_status(p, ec);
    return !ec && (fs::is_regular_file(st) || fs::is_directory(st));
#endif
}
inline bool validRoot(const Path &r) {
    if (!r.is_absolute() || r == r.root_path() || r.empty())
        return false;
#ifdef _WIN32
    auto v = r.root_path().native();
    if (v.size() != 3 || v[1] != L':')
        return false;
    auto ty = GetDriveTypeW(v.c_str());
    if (ty != DRIVE_FIXED && ty != DRIVE_REMOVABLE)
        return false;
#endif
    error_code ec;
    if (!fs::is_directory(r, ec))
        return false;
    for (Path q = r; q != q.root_path(); q = q.parent_path())
        if (!ordinary(q, q != r))
            return false;
    return true;
}
struct Mem {
    U total = 0, free = 0;
};
inline U reserveRam(Mem m) { return max<U>(1536 * MiB, m.total / 5); }
// Keep this leaf separately testable in the release PE.
#if defined(__GNUC__)
__attribute__((noinline))
#endif
inline U budget(Mem m, int limitMiB) {
    U reserve = reserveRam(m);
    if (m.free <= reserve || !m.total)
        return 0;
    U cap = limitMiB > 0 ? min(limitMiB, 4096) * MiB : 2048 * MiB;
    return min({cap, m.free / 3, m.free - reserve}) / MiB * MiB;
}
inline int rankOf(const Path &rel) {
    static const set<string> ok = {
        ".i3pack", ".i3s",      ".i3i",  ".i3w", ".i3r",   ".pak", ".utoc",  ".ucas",   ".rpf", ".bundle",
        ".assets", ".resource", ".ress", ".bsp", ".vpk",   ".map", ".pck",   ".ba2",    ".bsa", ".archive",
        ".wad",    ".big",      ".mpq",  ".ff",  ".forge", ".vfs", ".level", ".unity3d"};
    auto ext = low(rel.extension().u8string());
    if (!ok.count(ext))
        return -1;
    auto name = low(rel.generic_u8string());
    for (const char *token : {"map", "stage", "level", "world", "scene", "terrain", "arena"})
        if (name.find(token) != string::npos)
            return 0;
    if (ext == ".bsp")
        return 0;
    if (ext == ".i3pack" || ext == ".utoc" || ext == ".vpk")
        return 1;
    return 2;
}
struct File {
    Path path;
    U size = 0;
    int rank = 0;
};
struct Inventory {
    vector<File> files;
    U bytes = 0, skipped = 0, top = 0;
    bool limited = false;
};
struct Span {
    size_t file = 0;
    U start = 0, len = 0;
};
using Spans = vector<Span>;
struct Plan {
    Spans spans;
    U bytes = 0, count = 0;
};
struct Progress {
    atomic<bool> stop{false};
    atomic<U> done{0}, total{0}, seen{0};
};
inline Inventory scan(const Path &root, Progress &p) {
    Inventory out;
    if (!validRoot(root))
        return out;
    error_code ec;
    vector<Path> dirs{root};
    while (!dirs.empty() && !p.stop) {
        Path dir = dirs.back();
        dirs.pop_back();
        if (!ordinary(dir))
            continue;
        fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end;
        if (ec) {
            out.skipped++;
            continue;
        }
        for (; it != end && !p.stop; it.increment(ec)) {
            if (ec) {
                out.skipped++;
                break;
            }
            if (++p.seen > 150000 || out.files.size() >= 40000) {
                out.limited = true;
                break;
            }
            const auto &f = it->path();
            if (!ordinary(f))
                continue;
            if (it->is_directory(ec)) {
                auto n = low(f.filename().u8string());
                if (n.empty() || n[0] == '.' || n == "logs" || n == "crashdumps" || n == "backup" ||
                    n == "redist" || n == "installer")
                    continue;
                if (f.native().size() < 1800)
                    dirs.push_back(f);
                continue;
            }
            int rank = rankOf(f.lexically_relative(root));
            if (rank < 0 || !it->is_regular_file(ec))
                continue;
            auto size = it->file_size(ec);
            if (ec || size == 0 || size > 16ULL * 1024 * GiB) {
                out.skipped++;
                continue;
            }
            out.files.push_back({f, size, rank});
            out.bytes += size;
            out.top += rank == 0;
        }
        if (out.limited)
            break;
    }
    sort(out.files.begin(), out.files.end(), [](const File &a, const File &b) {
        if (a.rank != b.rank)
            return a.rank < b.rank;
        if (a.size != b.size)
            return a.size < b.size;
        return a.path.native() < b.path.native();
    });
    return out;
}
inline Plan makePlan(const Inventory &inv, U cap, const Spans *trace = nullptr) {
    Plan q;
    if (!cap)
        return q;
    vector<bool> picked(inv.files.size());
    auto put = [&](size_t i, U start, U n) {
        if (i >= inv.files.size() || start >= inv.files[i].size || q.bytes >= cap)
            return;
        n = min({n, inv.files[i].size - start, cap - q.bytes});
        if (!n)
            return;
        if (!picked[i]) {
            picked[i] = true;
            q.count++;
        }
        q.spans.push_back({i, start, n});
        q.bytes += n;
    };
    if (trace) {
        for (auto s : *trace) {
            put(s.file, s.start, s.len);
            if (q.bytes >= cap)
                break;
        }
    } else {
        // Give each priority group a fair share; keep reads contiguous per file.
        for (size_t first = 0; first < inv.files.size() && q.bytes < cap;) {
            size_t end = first + 1;
            while (end < inv.files.size() && inv.files[end].rank == inv.files[first].rank)
                end++;
            for (auto i = first; i < end && q.bytes < cap; i++) {
                U share = max<U>(256 * 1024, (cap - q.bytes) / (end - i));
                put(i, 0, share);
            }
            first = end;
        }
    }
    return q;
}
class Reader {
#ifdef _WIN32
    HANDLE h = INVALID_HANDLE_VALUE;
#else
    int fd = -1;
#endif
  public:
    Reader() = default;
    Reader(const Reader &) = delete;
    Reader &operator=(const Reader &) = delete;
    ~Reader() { closeFile(); }
    void closeFile() {
#ifdef _WIN32
        if (h != INVALID_HANDLE_VALUE)
            CloseHandle(h);
        h = INVALID_HANDLE_VALUE;
#else
        if (fd != -1)
            ::close(fd);
        fd = -1;
#endif
    }
    bool attach(const File &f, const Path &root) {
        closeFile();
        if (!below(root, f.path) || !ordinary(f.path))
            return false;
#ifdef _WIN32
        h = CreateFileW(f.path.c_str(), GENERIC_READ,
                        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                        FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;
        BY_HANDLE_FILE_INFORMATION z{};
        if (!GetFileInformationByHandle(h, &z) ||
            z.dwFileAttributes &
                (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE))
            return false;
        if (((U(z.nFileSizeHigh) << 32) | z.nFileSizeLow) != f.size)
            return false;
        wchar_t actual[32768];
        auto n = GetFinalPathNameByHandleW(h, actual, 32768, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        if (!n || n >= 32768)
            return false;
        wstring raw(actual, n);
        if (raw.rfind(L"\\\\?\\", 0) == 0)
            raw.erase(0, 4);
        return below(root, Path(raw)) && pathKey(Path(raw)) == pathKey(f.path);
#else
        fd = ::open(f.path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        struct stat st{};
        error_code ec;
        Path real = fs::canonical(f.path, ec);
        return fd >= 0 && !ec && below(root, real) && !fstat(fd, &st) && S_ISREG(st.st_mode) &&
               U(st.st_size) == f.size;
#endif
    }
#ifdef _WIN32
    HANDLE readOnlySection()const{return h==INVALID_HANDLE_VALUE?nullptr:CreateFileMappingW(h,nullptr,PAGE_READONLY,0,0,nullptr);}
#endif
    bool seek(U pos) {
#ifdef _WIN32
        LARGE_INTEGER v;
        v.QuadPart = pos;
        return SetFilePointerEx(h, v, nullptr, FILE_BEGIN) != 0;
#else
        return ::lseek(fd, pos, SEEK_SET) >= 0;
#endif
    }
    size_t readSome(char *buf, size_t n) {
#ifdef _WIN32
        DWORD got = 0;
        return ReadFile(h, buf, (DWORD)n, &got, nullptr) ? got : 0;
#else
        auto got = ::read(fd, buf, n);
        return got > 0 ? size_t(got) : 0;
#endif
    }
};
struct Result {
    U bytes = 0, errors = 0, files = 0;
    bool stopped = false, pressure = false;
    double sec = 0;
};
inline Result warm(const Path &root, const Inventory &inv, const Plan &plan, Progress &p,
                   const function<Mem()> &mem) {
    auto start = Clock::now();
    Result res;
    Reader r;
    size_t last = SIZE_MAX;
    bool opened = false, counted = false;
    p.done = 0;
    p.total = plan.bytes;
    vector<char> buf(MiB);
    U nextCheck = 0;
    for (auto s : plan.spans) {
        if (p.stop || res.pressure)
            break;
        if (s.file >= inv.files.size()) {
            res.errors++;
            continue;
        }
        if (last != s.file) {
            opened = r.attach(inv.files[s.file], root);
            last = s.file;
            counted = false;
            if (!opened)
                res.errors++;
        }
        if (!opened)
            continue;
        if (!r.seek(s.start)) {
            res.errors++;
            continue;
        }
        while (s.len && !p.stop) {
            if (res.bytes >= nextCheck) {
                auto ram = mem();
                if (ram.free <= reserveRam(ram)) {
                    res.pressure = true;
                    break;
                }
                nextCheck = res.bytes + 16 * MiB;
            }
            auto got = r.readSome(buf.data(), min<U>(s.len, buf.size()));
            if (!got) {
                res.errors++;
                break;
            }
            if (!counted) {
                counted = true;
                res.files++;
            }
            res.bytes += got;
            s.len -= got;
            p.done = res.bytes;
        }
    }
    res.stopped = p.stop.load();
    res.sec = chrono::duration<double>(Clock::now() - start).count();
    return res;
}

inline vector<string> fields(const string &line, char delim) {
    vector<string> v;
    string f;
    bool quote = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (c == '"') {
            if (quote && i + 1 < line.size() && line[i + 1] == '"') {
                f += '"';
                ++i;
            } else
                quote = !quote;
        } else if (c == delim && !quote) {
            v.push_back(f);
            f.clear();
            if (v.size() > 512)
                return {};
        } else if (c != '\r')
            f += c;
    }
    v.push_back(f);
    return quote ? vector<string>{} : v;
}
struct Table {
    map<string, size_t> idx;
    char delim = ',';
    bool head(string line) {
        if (line.rfind("\xef\xbb\xbf", 0) == 0)
            line.erase(0, 3);
        auto row = fields(line, ',');
        auto alt = fields(line, ';');
        if (alt.size() > row.size()) {
            row = move(alt);
            delim = ';';
        }
        for (size_t i = 0; i < row.size(); i++)
            idx[low(row[i])] = i;
        return !idx.empty();
    }
    string get(const vector<string> &v, const string &k) const {
        auto it = idx.find(k);
        return it != idx.end() && it->second < v.size() ? v[it->second] : "";
    }
};
inline bool detailNumber(const string &s, const string &label, U &x) {
    auto p = s.find(label);
    if (p == string::npos)
        return false;
    p += label.size();
    while (p < s.size() && s[p] == ' ')
        p++;
    x = 0;
    int digits = 0;
    for (; p < s.size(); ++p) {
        if (s[p] >= '0' && s[p] <= '9') {
            if (++digits > 16)
                return false;
            x = 10 * x + U(s[p] - '0');
        } else if ((s[p] == ',' || s[p] == '.') && p + 1 < s.size() && s[p + 1] >= '0' && s[p + 1] <= '9')
            continue;
        else
            break;
    }
    return digits > 0;
}
// Only use offsets into files that were independently discovered by scan.
// Never open paths supplied by the CSV.
inline Spans tracePlan(istream &in, const Inventory &inv, Progress &p) {
    string line;
    Table t;
    if (!getline(in, line) || !t.head(line) || !t.idx.count("operation") || !t.idx.count("path") ||
        !t.idx.count("detail") || !t.idx.count("result"))
        return {};
    map<string, size_t> look;
    for (size_t i = 0; i < inv.files.size(); ++i)
        look[pathKey(inv.files[i].path)] = i;
    Spans v;
    size_t rows = 0;
    while (!p.stop && getline(in, line)) {
        if (++rows > 500000 || line.size() > 65536)
            return {};
        auto f = fields(line, t.delim);
        if (low(t.get(f, "operation")) != "readfile" || low(t.get(f, "result")) != "success")
            continue;
        auto key = t.get(f, "path");
        if (key.empty() || key.size() > 8192)
            continue;
        auto it = look.find(pathKey(fs::u8path(key)));
        if (it == look.end())
            continue;
        U off, n;
        auto detail = low(t.get(f, "detail"));
        if (!detailNumber(detail, "offset:", off) || !detailNumber(detail, "length:", n) || !n)
            continue;
        auto size = inv.files[it->second].size;
        if (off >= size)
            continue;
        v.push_back({it->second, off, min(n, size - off)});
    }
    sort(v.begin(), v.end(),
         [](auto a, auto b) { return a.file != b.file ? a.file < b.file : a.start < b.start; });
    Spans out;
    for (auto s : v) {
        if (!out.empty() && out.back().file == s.file && out.back().start + out.back().len >= s.start) {
            auto &last = out.back();
            last.len = max(last.len, s.start + s.len - last.start);
        } else
            out.push_back(s);
    }
    return out;
}
inline double median(vector<double> v) {
    if (v.empty())
        return 0;
    sort(v.begin(), v.end());
    return (v[v.size() / 2] + v[(v.size() - 1) / 2]) / 2;
}
struct Fps {
    double fps = 0, p99 = 0;
    size_t n = 0;
    string name;
    double low1 = 0;
};
inline Fps readFPS(istream &in, Progress &p, const string &preferred = {}) {
    string line;
    Table t;
    Fps out;
    if (!getline(in, line) || !t.head(line))
        return out;
    string field;
    for (string candidate : {"msbetweenpresents", "frametime", "cpuframetime", "cpustarttime"})
        if (t.idx.count(candidate)) {
            field = candidate;
            break;
        }
    if (field.empty())
        return out;
    map<vector<string>, vector<double>> series;
    map<vector<string>, double> prior;
    size_t rows = 0;
    while (!p.stop && getline(in, line)) {
        if (++rows > 500000 || line.size() > 65536)
            return {};
        auto v = fields(line, t.delim);
        string ms = t.get(v, field);
        if (t.delim == ';')
            replace(ms.begin(), ms.end(), ',', '.');
        char *end = nullptr;
        double x = strtod(ms.c_str(), &end);
        if (!end || end == ms.c_str() || *end || x < 0 || !isfinite(x))
            continue;
        auto name = t.get(v, "application"), pid = t.get(v, "processid"),
             swap = t.get(v, "swapchainaddress");
        if (name.size() > 512 || pid.size() > 30 || swap.size() > 64)
            continue;
        vector<string> key{name, pid, swap};
        if (field == "cpustarttime") {
            if (prior.size() > 4096)
                return {};
            auto it = prior.find(key);
            if (it == prior.end()) {
                prior[key] = x;
                continue;
            }
            double now = x;
            x -= it->second;
            it->second = now;
        }
        if (x > 0 && x < 60000)
            series[key].push_back(x);
        if (series.size() > 4096)
            return {};
    }
    bool matched = false;
    for (auto &entry : series) {
        auto &v = entry.second;
        bool exact = !preferred.empty() && low(entry.first.front()) == low(preferred);
        if (v.size() < 30 || (matched && !exact) || (exact == matched && v.size() <= out.n))
            continue;
        matched = exact;
        double total = 0;
        for (auto x : v)
            total += x;
        sort(v.begin(), v.end());
        out = {1000 * v.size() / total, v[(v.size() * 99 + 99) / 100 - 1], v.size(), entry.first.front()};
        size_t n = (v.size() + 99) / 100;
        double slow = 0;
        for (size_t j = 0; j < n; j++)
            slow += v[v.size() - 1 - j];
        out.low1 = 1000. * n / slow;
    }
    return out;
}
struct Sample {
    bool boost = false;
    double elapsed = 0, prep = 0;
};
struct Summary {
    size_t na = 0, nb = 0;
    double a = 0, b = 0, totalB = 0;
};
inline Summary summarize(const vector<Sample> &v) {
    vector<double> a, b, tot;
    for (auto s : v) {
        if (s.boost) {
            b.push_back(s.elapsed);
            tot.push_back(s.elapsed + s.prep);
        } else
            a.push_back(s.elapsed);
    }
    return {a.size(), b.size(), median(a), median(b), median(tot)};
}
} // namespace aic
