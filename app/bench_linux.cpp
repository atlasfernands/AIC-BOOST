// Linux-only measurement using private synthetic data. No global cache flush.
#include "engine.hpp"
#include <sys/mman.h>
#include <iostream>
using namespace aic;
int main() {
    Path root = fs::current_path() / ("private_" + to_string(Clock::now().time_since_epoch().count()));
    if (!fs::create_directory(root))
        return 1;
    struct Erase {
        Path p;
        ~Erase() {
            error_code ec;
            fs::remove_all(p, ec);
        }
    } erase{root};
    Path f = root / "Stage.i3Pack";
    constexpr U size = 128 * MiB;
    int h = open(f.c_str(), O_CREAT | O_EXCL | O_RDWR, 0600);
    if (h < 0)
        return 2;
    vector<char> chunk(MiB);
    for (size_t i = 0; i < chunk.size(); i++)
        chunk[i] = char((i * 13 + i / 64) % 251);
    for (U i = 0; i < size; i += MiB)
        if (write(h, chunk.data(), chunk.size()) != ssize_t(chunk.size()))
            return 3;
    if (fsync(h) != 0)
        return 4;
    auto resident = [&]() {
        auto mem = mmap(nullptr, size, PROT_READ, MAP_SHARED, h, 0);
        if (mem == MAP_FAILED)
            return -1.;
        vector<unsigned char> page(size / sysconf(_SC_PAGESIZE));
        int ok = mincore(mem, size, page.data());
        munmap(mem, size);
        if (ok)
            return -1.;
        return 100. * count_if(page.begin(), page.end(), [](int n) { return n & 1; }) / page.size();
    };
    auto cold = [&]() {
        int status = posix_fadvise(h, 0, 0, POSIX_FADV_DONTNEED);
        if (status)
            return -1.;
        return resident();
    };
    auto play = [&]() {
        auto start = Clock::now();
        ifstream in(f, ios::binary);
        U bytes = 0;
        char c = 0;
        while (in.read(chunk.data(), chunk.size())) {
            bytes += in.gcount();
            c ^= chunk[38];
        }
        if (bytes != size || c)
            throw runtime_error("read failed");
        return chrono::duration<double, milli>(Clock::now() - start).count();
    };
    cout << "round,cachedA_pct,readA_ms,cachedB_pct,prepB_ms,afterPrep_pct,readB_ms,totalB_ms\n";
    for (int i = 0; i < 7; i++) {
        double ca = 0, a = 0, cb = 0, b = 0, pre = 0, after = 0;
        auto A = [&]() {
            ca = cold();
            a = play();
        };
        auto B = [&]() {
            cb = cold();
            auto t = Clock::now();
            Progress p;
            auto inv = scan(root, p);
            auto q = makePlan(inv, size);
            auto r = warm(root, inv, q, p, [] { return Mem{16 * GiB, 10 * GiB}; });
            if (r.bytes != size)
                throw runtime_error("incomplete");
            pre = chrono::duration<double, milli>(Clock::now() - t).count();
            after = resident();
            b = play();
        };
        if (i % 2) {
            B();
            A();
        } else {
            A();
            B();
        }
        cout << i + 1 << "," << ca << "," << a << "," << cb << "," << pre << "," << after << "," << b << ","
             << pre + b << "\n";
    }
    close(h);
}
