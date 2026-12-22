"""Inspect installer tables and byte-compare the archive payload. No installation."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib,subprocess,json,sys,pefile
msi=Path(sys.argv[1]).resolve()
stage=Path(sys.argv[2]).resolve()
def command(*a):return subprocess.check_output(['msiinfo',a[0],str(msi),*a[1:]],text=True)
def table(name):
    rows=command('export',name).splitlines()
    columns=rows[0].split('\t')
    return [dict(zip(columns,r.split('\t'))) for r in rows[3:]]
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
summary=command('suminfo')
assert 'x64;1046' in summary
props={r['Property']:r['Value'] for r in table('Property')}
assert props['ALLUSERS']=='1' and props['ProductVersion']=='0.5.0'
assert table('Media')[0]['Cabinet']=='#boost.cab' and len(table('Media'))==1
directories={r['Directory']:r for r in table('Directory')}
assert directories['AICDir']['Directory_Parent']=='ProgramFiles64Folder'
assert directories['AICDir']['DefaultDir']=='AIC'
assert directories['INSTALLDIR']['DefaultDir']=='AIC Boost'
assert directories['INSTALLDIR']['Directory_Parent']=='AICDir'
components={r['Component']:r for r in table('Component')}
assert all(int(c['Attributes'])&256 for c in components.values())
assert set(components)=={r['Component_'] for r in table('FeatureComponents')}
assert len(table('Feature'))==1 and not table('CustomAction')
short=table('Shortcut')
assert len(short)==2 and {s['Directory_'] for s in short}=={'ProgramMenuFolder','DesktopFolder'}
assert all(s['Target']=='[#FAIC_Boost_exe]' and s['WkDir']=='INSTALLDIR' for s in short)
service,=table('ServiceInstall')
assert service['Name']=='AICBoostVPN' and service['ServiceType']=='16' and service['StartType']=='3'
assert service['Arguments']=='-instance interactive AICBoost'
assert components[service['Component_']]['KeyPath']=='Fopenvpnserv_exe'
ctl,=table('ServiceControl')
assert ctl['Name']==service['Name'] and int(ctl['Event'])==162 and ctl['Wait']=='1'
reg=table('Registry')
assert any(r['Key']==r'SOFTWARE\OpenVPNAICBoost' and not r['Name'] and r['Root']=='2' and r['Value']=='[INSTALLDIR]' for r in reg)
assert any(r['Name']=='exe_path' and r['Value']=='[#Fopenvpn_exe]' for r in reg)
assert {'InstallFiles','InstallServices','DeleteServices','StopServices','CreateShortcuts','RemoveShortcuts','RemoveFiles','RemoveRegistryValues','WriteRegistryValues'} <= {a['Action'] for a in table('InstallExecuteSequence')}
files={}
os_dlls=set('advapi32.dll comdlg32.dll crypt32.dll dnsapi.dll dwmapi.dll fwpuclnt.dll gdi32.dll gdiplus.dll iphlpapi.dll kernel32.dll msvcrt.dll ncrypt.dll netapi32.dll ntdll.dll ole32.dll powrprof.dll rpcrt4.dll setupapi.dll shell32.dll shlwapi.dll user32.dll tdh.dll wlanapi.dll d3d9.dll userenv.dll ws2_32.dll'.split())
with TemporaryDirectory() as d:
    subprocess.run(['msiextract',str(msi)],cwd=d,check=True,stdout=subprocess.DEVNULL)
    paths=[i for i in Path(d).rglob('*') if i.is_file()]
    assert set(p.name for p in paths)=={p['FileName'] for p in table('File')} and len(paths)==17
    assert {i.name for i in paths if i.suffix.lower() in {'.exe','.dll'}}=={'AIC-Boost.exe','AIC-VPN.exe','openvpn.exe','openvpnserv.exe','wintun.dll'}
    for f in sorted(paths):
        assert f.read_bytes()==(stage/f.name).read_bytes(),f
        files[f.name]=row=dict(bytes=f.stat().st_size,sha256=sha(f))
        if f.suffix in ('.exe','.dll'):
            p=pefile.PE(str(f))
            assert p.FILE_HEADER.Machine==0x8664
            assert p.OPTIONAL_HEADER.DllCharacteristics & 0x160 == 0x160
            row['dependencies']=sorted(t.dll.decode().lower() for t in p.DIRECTORY_ENTRY_IMPORT)
            assert set(row['dependencies'])<=os_dlls
            if f.name=='wintun.dll':
                assert sha(f)=='e5da8447dc2c320edc0fc52fa01885c103de8c118481f683643cacc3220dafce'
                assert p.OPTIONAL_HEADER.DATA_DIRECTORY[4].Size>0
            if f.name=='openvpn.exe':
                assert b'wintun' in f.read_bytes().lower() and b'2.6.24' in f.read_bytes()
            p.close()
print(json.dumps(dict(name=msi.name,sha256=sha(msi),files=files,shortcuts=short,service=service,scope='Structural inspection and extraction only. Windows installation not run.'),ensure_ascii=False,indent=2))
