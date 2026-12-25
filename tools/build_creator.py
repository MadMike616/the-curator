"""Build the Windows creator; public by default. MIT, MadMike."""
from pathlib import Path
import argparse,os,subprocess,sys,sysconfig,shutil,re

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    parser.add_argument('--onefile',action='store_true',help='Optional single-file bundle; the default executable uses a sibling _internal runtime folder.');parser.add_argument('--onedir',action='store_true',help=argparse.SUPPRESS);args=parser.parse_args()
    source=Path(__file__).resolve().parents[1];out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    entry=source/'tools'/'creator.py'
    if not entry.is_file():raise SystemExit('This source package does not contain that creator edition.')
    declared=(source/'VERSION').read_text().strip();base=declared.split('-')[0]
    version=declared
    fixed=tuple(map(int,base.split('.')))+(0,)
    version_file=out/'creator-version.txt'
    values={'CompanyName':'MadMike','Author':'MadMike','FileDescription':'The Curator — Creator',
            'FileVersion':version,'ProductVersion':version,'ProductName':'The Curator',
            'OriginalFilename':'Merchant Creator.exe','InternalName':'MerchantCreator','LegalCopyright':'Copyright 2026 MadMike. MIT License.'}
    version_file.write_text('VSVersionInfo(ffi=FixedFileInfo(filevers='+repr(fixed)+',prodvers='+repr(fixed)+',mask=0x3f,flags=0,OS=0x40004,fileType=1,subtype=0,date=(0,0)),kids=[StringFileInfo([StringTable("040904b0",['+
        ','.join('StringStruct('+repr(k)+','+repr(v)+')' for k,v in values.items())+'])]),VarFileInfo([VarStruct("Translation",[1033,1200])])])',encoding='utf-8')
    env=dict(os.environ);env['PYINSTALLER_CONFIG_DIR']=str(out/'cache')
    command=[sys.executable,'-m','PyInstaller','--noconfirm','--clean','--windowed','--onefile' if args.onefile else '--onedir',
             '--name','Merchant Creator','--version-file',str(version_file),'--distpath',str(out/'dist'),
             '--workpath',str(out/'work'),'--specpath',str(out),'--paths',str(source/'tools')]
    # Keep redistribution notices with the executable, including Python/Tcl/Tk.
    notices=out/'licenses';notices.mkdir(exist_ok=True)
    shutil.copy2(source/'LICENSE',notices/'PLUGIN-MIT.txt')
    python_license=Path(sys.base_prefix)/'LICENSE.txt'
    if python_license.is_file():shutil.copy2(python_license,notices/'PYTHON-LICENSE.txt')
    for folder,label in [('tcl/tcl8.6','TCL'),('tcl/tk8.6','TK')]:
        license_file=Path(sys.base_prefix)/folder/'license.terms'
        if label=='TCL' and not license_file.is_file():license_file=source/'third_party/TCL-LICENSE.txt'
        if not license_file.is_file():raise SystemExit('Missing bundled dependency license: '+str(license_file))
        shutil.copy2(license_file,notices/(label+'-LICENSE.txt'))
    command+=['--add-data',str(notices)+';licenses']
    for name in ('curator-model.json','curator-combined.animations','curator-combined.timelines','curator-state-machine.json'):
        command+=['--add-data',str(source/'resources'/name)+';resources']
    command+=['--add-data',str(source/'resources/curator_strings.json')+';resources']
    command+=['--add-data',str(source/'presets/base.curator')+';presets']
    command += [str(entry)]
    subprocess.run(command,env=env,check=True)

if __name__=='__main__':main()
