"""Check our own x64 PE and test its RAM budget function in an isolated x64 CPU emulator."""
from pathlib import Path
import re, hashlib, struct, json
from xml.etree import ElementTree
import pefile
from unicorn import Uc, UC_ARCH_X86, UC_MODE_64
from unicorn.x86_const import UC_X86_REG_RCX,UC_X86_REG_RDX,UC_X86_REG_RSP,UC_X86_REG_RAX,UC_X86_REG_RIP
out = Path(__file__).parent / "out"
exe = (out/"AIC-Boost.exe").read_bytes()
p = pefile.PE(data=exe)
assert p.FILE_HEADER.Machine == 0x8664 and p.OPTIONAL_HEADER.Subsystem == 2
assert p.OPTIONAL_HEADER.DllCharacteristics & 0x160 == 0x160
dlls = sorted(t.dll.decode().lower() for t in p.DIRECTORY_ENTRY_IMPORT)
assert set(dlls) <= set("advapi32.dll powrprof.dll dnsapi.dll iphlpapi.dll comdlg32.dll dwmapi.dll gdiplus.dll kernel32.dll msvcrt.dll ole32.dll shell32.dll user32.dll tdh.dll wlanapi.dll d3d9.dll gdi32.dll".split())
names = {fn.name for t in p.DIRECTORY_ENTRY_IMPORT for fn in t.imports}
assert {b"Direct3DCreate9",b"StartTraceW",b"EnableTraceEx2",b"OpenTraceW",b"ProcessTrace",b"ControlTraceW",b"WlanSetInterface",b"CreateToolhelp32Snapshot",b"EnumWindows",b"SetLayeredWindowAttributes",b"GetForegroundWindow",b"ReplaceFileW",b"EnumDisplaySettingsW",b"ChangeDisplaySettingsExW",b"IcmpSendEcho",b"GetBestInterface",b"ShellExecuteW",b"PowerSetActiveScheme",b"DnsQuery_W",b"GetSystemTimes",b"ReadFile",b"SetPriorityClass",b"RegisterHotKey",b"GlobalMemoryStatusEx"} <= names
assert not {b"WriteProcessMemory",b"CreateRemoteThread",b"ReadProcessMemory",b"SetWindowsHookExW",b"VirtualAllocEx"} & names
res = {t.id:t for t in p.DIRECTORY_ENTRY_RESOURCE.entries}
assert {3,14,16,24} <= set(res)
s = res[24].directory.entries[0].directory.entries[0].data.struct
doc = ElementTree.fromstring(p.get_data(s.OffsetToData, s.Size))
assert doc.find(".//{*}requestedExecutionLevel").get("level")=="asInvoker"
assert p.VS_FIXEDFILEINFO[0].FileVersionMS == 5 and p.VS_FIXEDFILEINFO[0].FileVersionLS == 0
helper = pefile.PE(str(out/"AIC-VPN.exe"))
assert helper.FILE_HEADER.Machine==0x8664 and helper.OPTIONAL_HEADER.DllCharacteristics&0x160==0x160
manifest=next(t for t in helper.DIRECTORY_ENTRY_RESOURCE.entries if t.id==24).directory.entries[0].directory.entries[0].data.struct
assert ElementTree.fromstring(helper.get_data(manifest.OffsetToData,manifest.Size)).find(".//{*}requestedExecutionLevel").get("level")=="requireAdministrator"
assert {b"StartServiceW",b"GetNamedPipeServerProcessId",b"GetUnicastIpAddressTable",b"LoadLibraryExW",b"QueryFullProcessImageNameW"}<={f.name for d in helper.DIRECTORY_ENTRY_IMPORT for f in d.imports}
link = (out/"boost.map").read_text(errors="ignore")
addr = int(re.search(r"(0x[\da-f]+)\s+aic::budget\(aic::Mem, int\)", link)[1], 16)
emu = Uc(UC_ARCH_X86, UC_MODE_64)
base = p.OPTIONAL_HEADER.ImageBase
emu.mem_map(base, p.OPTIONAL_HEADER.SizeOfImage)
emu.mem_write(base, p.get_memory_mapped_image())
stack, arg, sentinel = 0x10ffb8, 0x100100, 0x100400
emu.mem_map(0x100000,0x10000)
def run(total, avail, requested):
    emu.mem_write(arg,struct.pack("<QQ",total,avail))
    emu.mem_write(stack,struct.pack("<Q",sentinel))
    emu.reg_write(UC_X86_REG_RSP,stack)
    emu.reg_write(UC_X86_REG_RCX,arg)
    emu.reg_write(UC_X86_REG_RDX,requested)
    emu.emu_start(addr, sentinel, count=256)
    assert emu.reg_read(UC_X86_REG_RIP)==sentinel
    return emu.reg_read(UC_X86_REG_RAX)
M = 2**20
count=0
for t in [0,2,4,6,8,12,16,32,64,128]:
    total=t*1024*M
    reserve=max(total//5,1536*M)
    for avail in [0,total//10,total//3,total//2,total,reserve-1,reserve,reserve+1,reserve+M,4*1024*M]:
        for request in [0,512,1024,2048,4096,8192]:
            expected=max(0,min(4096,request or 2048,avail//(3*M),(avail-reserve)//M))*M if total else 0
            assert run(total,avail,request)==expected
            count+=1
print(json.dumps(dict(file="AIC-Boost.exe",sha256=hashlib.sha256(exe).hexdigest(),bytes=len(exe),
                     subsystem="Win64 GUI",dependencies=dlls,manifest="asInvoker",ram_budget_cases=count,helper="AIC-VPN.exe • requireAdministrator",
                     scope="PE metadata and emulated x64 arithmetic only. No Windows UI or game execution."),
                 indent=2))
