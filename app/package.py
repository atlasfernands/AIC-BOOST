"""Build the single x64, per-machine MSI. No installer custom commands."""
import argparse, hashlib, os, shutil, uuid, subprocess
from pathlib import Path
import xml.etree.ElementTree as ET
root=Path(__file__).resolve().parent
parser=argparse.ArgumentParser()
parser.add_argument('third',type=Path)
parser.add_argument('stage',type=Path)
parser.add_argument('dest',type=Path)
args=parser.parse_args()
third,stage,dest=[i.resolve() for i in [args.third,args.stage,args.dest]]
stage.mkdir(parents=True,exist_ok=True)
dest.parent.mkdir(parents=True,exist_ok=True)
files={k:root/'out'/k for k in ['AIC-Boost.exe','AIC-VPN.exe']}
for k in ['AIC-Arena.html','LOADINGMAP-Laboratorio.html','AIC-Voz.html','Cadencia.html','LEIA-ME.txt']:files[k]=root/k
for k in ['openvpn.exe','openvpnserv.exe','wintun.dll']:files[k]=third/k
licenses={'OpenVPN.txt':third/'openvpn-2.6.24/COPYING','GPL2.txt':third/'openvpn-2.6.24/COPYRIGHT.GPL',
        'OpenSSL.txt':third/'openssl-3.5.10/LICENSE.txt','Wintun.txt':third/'wintun-license.txt','TAP.txt':third/'tap-license'}
for f in sorted((root/'Avisos').glob('*.txt')):licenses[f.name]=f
assert hashlib.sha256(files['wintun.dll'].read_bytes()).hexdigest()=='e5da8447dc2c320edc0fc52fa01885c103de8c118481f683643cacc3220dafce'
def guid(txt):return str(uuid.uuid5(uuid.NAMESPACE_URL,'urn:aic:boost:windows-x64:'+txt)).upper()
def elem(p,tag,**args):return ET.SubElement(p,tag,args)
w=ET.Element('Wix',xmlns='http://schemas.microsoft.com/wix/2006/wi')
prod=elem(w,'Product',Id=guid('0.6.0'),Name='AIC Boost',Manufacturer='AIC',Language='1046',Codepage='1252',Version='0.6.0',UpgradeCode=guid('upgrades'))
elem(prod,'Package',Description='AIC Boost para Windows x64',InstallerVersion='500',Compressed='yes',InstallScope='perMachine',SummaryCodepage='1252')
elem(prod,'MajorUpgrade',DowngradeErrorMessage='Já existe uma versão mais recente do AIC Boost.')
elem(prod,'Media',Id='1',Cabinet='boost.cab',EmbedCab='yes')
shutil.copyfile(root/'boost.ico',stage/'boost.ico')
elem(prod,'Icon',Id='AICBoost.exe',SourceFile='boost.ico')
elem(prod,'Property',Id='ARPPRODUCTICON',Value='AICBoost.exe')
target=elem(prod,'Directory',Id='TARGETDIR',Name='SourceDir')
pf=elem(target,'Directory',Id='ProgramFiles64Folder')
vendor=elem(pf,'Directory',Id='AICDir',Name='AIC')
folder=elem(vendor,'Directory',Id='INSTALLDIR',Name='AIC Boost')
notice=elem(folder,'Directory',Id='NOTICE',Name='Avisos')
elem(target,'Directory',Id='ProgramMenuFolder')
elem(target,'Directory',Id='DesktopFolder')
feature=elem(prod,'Feature',Id='Core',Title='AIC Boost',Level='1',Absent='disallow')
def component(parent,k):
 c=elem(parent,'Component',Id='C'+k,Guid=guid('component-'+k),Win64='yes')
 elem(feature,'ComponentRef',Id='C'+k)
 return c
for parent,table in [(folder,files),(notice,licenses)]:
 for name,path in table.items():
  assert path.stat().st_size>50
  key=name.replace('-','_').replace('.','_')
  c=component(parent,key)
  loc=stage/name
  if path.suffix in ['.txt','.html'] and path.parent==root:
   text=path.read_text(encoding='utf-8-sig').replace('\n','\r\n')
   loc.write_text(text,encoding='utf-8-sig' if path.suffix=='.txt' else 'utf-8')
  else:shutil.copyfile(path,loc)
  elem(c,'File',Id='F'+key,Name=name,Source=name,KeyPath='yes',DiskId='1')
  if name=='openvpnserv.exe':
   elem(c,'ServiceInstall',Id='SvcInstall',Name='AICBoostVPN',DisplayName='AIC Boost VPN',Description='Serviço do OpenVPN para o AIC Boost. Início sob demanda.',Type='ownProcess',Start='demand',ErrorControl='normal',Vital='yes',Arguments='-instance interactive AICBoost')
   elem(c,'ServiceControl',Id='SvcControl',Name='AICBoostVPN',Stop='both',Remove='uninstall',Wait='yes')
settings=component(folder,'NetworkSettings')
for i,(name,val) in enumerate([(None,'[INSTALLDIR]'),('exe_path','[#Fopenvpn_exe]'),('config_dir','[INSTALLDIR]Config')]):
 a={} if name is None else {'Name':name}
 elem(settings,'RegistryValue',Id='NetSetting'+str(i),Root='HKLM',Key=r'SOFTWARE\OpenVPNAICBoost',Type='string',Value=val,KeyPath='yes' if i==0 else 'no',**a)
short=component(folder,'Shortcuts')
for d in ['ProgramMenuFolder','DesktopFolder']:
 elem(short,'Shortcut',Id='Shortcut'+d,Directory=d,Name='AIC Boost',Description='Painel de desempenho e rede',Target='[#FAIC_Boost_exe]',WorkingDirectory='INSTALLDIR',Icon='AICBoost.exe',IconIndex='0')
elem(short,'RegistryValue',Id='VersionInstalled',Root='HKLM',Key=r'SOFTWARE\AIC\Boost',Name='Version',Type='string',Value='0.6.0',KeyPath='yes')
ET.indent(w)
ET.ElementTree(w).write(stage/'setup.wxs',encoding='utf-8',xml_declaration=True)
subprocess.run(['wixl','-a','x64','-o',str(dest),'setup.wxs'],cwd=stage,check=True)
subprocess.run(['msibuild',str(dest),'-s','AIC Boost para Windows x64','AIC','x64;1046'],check=True)
print('MSI',dest.name,dest.stat().st_size,hashlib.sha256(dest.read_bytes()).hexdigest())
