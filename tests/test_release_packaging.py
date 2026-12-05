"""Build both label modes from the same freshly compiled embedded payload."""
from _paths import ROOT, SOURCE, QC
from pathlib import Path
import hashlib,json,subprocess,sys,tempfile,xml.etree.ElementTree as E,zipfile
from install import package_files,install
dol,packager=map(Path,sys.argv[1:3]);version=sys.argv[3];ident='1234abcd'
with tempfile.TemporaryDirectory() as temp:
 root=Path(temp);packages=[]
 for public in (False,True):
  package=root/('ACCF_OutdoorFurniture_v'+version+('' if public else '-local-'+ident));packages.append(package)
  args=[sys.executable,str(packager),str(dol),str(package),'--version',version,'--local-id',ident,'--readme',str(ROOT/'README.md')]
  if public:args.append('--public')
  subprocess.run(args,check=True,stdout=subprocess.DEVNULL)
  xml=next(package.glob('*.xml'));option=E.parse(xml).find('./options/section/option')
  assert [c.get('name') for c in option.findall('choice')]==['Enabled','Disabled']
  if public:
   assert xml.name=='OutdoorFurnitureV'+version+'-RUUE01_00.xml' and option.get('name')=='Outdoor Furniture v'+version
   assert ident not in (package/'README.txt').read_text(encoding='utf-8')
  else:assert ident in xml.name and ident in option.get('name')
  metadata={'version':version,'build_id':'local-'+ident,'release_kind':'public' if public else 'private','build_label':'v'+version+('' if public else '-local-'+ident)}
  with zipfile.ZipFile(Path(str(package)+'.zip'),'a') as z:z.writestr('build-info.json',json.dumps(metadata))
  metadata['archive_sha256']=hashlib.sha256(Path(str(package)+'.zip').read_bytes()).hexdigest()
  (package/'build-info.json').write_text(json.dumps(metadata),encoding='utf-8')
  info,manifest,files=package_files(package);target=root/('public-install' if public else 'private-install');target.mkdir()
  install(package,target,backup_dir=root/'backups')
  assert (target/('OutdoorFurnitureV'+version+'-RUUE01_00.xml')).read_bytes()==manifest.read_bytes()
  assert all((target/relative).read_bytes()==source.read_bytes() for source,relative in files)
 private,public=packages
 assert {p.name:p.read_bytes() for p in (private/'patch').iterdir()}=={p.name:p.read_bytes() for p in (public/'patch').iterdir()}
print('PASS: hash-free public XML/option/README/package labels, timestamped private labels, identical gameplay overlay bytes and both installer modes; fixtures remain local and temporary')
