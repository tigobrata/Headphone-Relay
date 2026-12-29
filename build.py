#!/usr/bin/env python3
"""Build a local app from reviewed sources. Never installs the result."""
import argparse,hashlib,os,platform,plistlib,re,shutil,struct,subprocess,sys,tempfile
from pathlib import Path
src=Path(__file__).resolve().parent
comp=src/'Kit/Components'
gm=Path('Optional/Live AirPods Game Mode')
version='0.5.0'
minimum_os='14.0'
def run(*a,**kw):
    subprocess.run(list(map(str,a)),check=True,**kw)
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def compile_file(source,out,arch,minimum):
    run('/usr/bin/xcrun','--sdk','macosx','clang','-O2','-g0','-arch',arch,'-std=gnu11',
        '-mmacosx-version-min='+minimum,'-Wall','-Wno-multichar','-Wno-unused-function',
        '-fstack-protector-strong','-fno-omit-frame-pointer',source,'-o',out)
def universal(images,out):
    if len(images)==1:
        shutil.copyfile(images[0],out)
    else:
        body=bytearray(struct.pack('>II',0xcafebabe,len(images)))
        off=16384
        for file in images:
            image=file.read_bytes()
            magic,cpu,sub=struct.unpack_from('<III',image)
            if magic!=0xfeedfacf or cpu not in (0x0100000c,0x01000007):raise ValueError('architecture')
            body.extend(struct.pack('>IIIII',cpu,sub,off,len(image),14))
            off+=((len(image)+16383)//16384)*16384
        for file in images:
            body.extend(bytes((-len(body))%16384));body.extend(file.read_bytes())
        out.write_bytes(body)
    out.chmod(0o755)
def verify(bundle):
    run('/usr/bin/codesign','--verify','--strict','--deep','--all-architectures',bundle)
def tests(scratch):
    for folder in (comp/'Source',comp/gm/'Source'):
        for f in sorted(folder.glob('test*.c')):
            out=scratch/f.stem
            compile_file(f,out,platform.machine(),minimum_os)
            run(out,cwd=scratch,timeout=35)
def build(out,identity='-',test=True):
    if sys.platform!='darwin' or os.geteuid()==0:raise SystemExit('Build as a standard user on macOS.')
    if identity!='-' and not re.fullmatch(r'Developer ID Application: [^\r\n]+ \([A-Z0-9]{10}\)',identity):
        raise SystemExit('Use the full Developer ID Application certificate name.')
    if out.exists() or out.is_symlink():raise SystemExit('Choose a new build folder.')
    for f in src.rglob('*'):
        if f.is_symlink():raise SystemExit('Source contains a link.')
    out.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent,prefix='relay-') as name:
        work=Path(name)
        if test:
            tests(work)
        stage=work/'package'
        app=stage/'Headphone Relay.app'
        res=app/'Contents/Resources'
        res.mkdir(parents=True)
        for f in ('Mark.icns','LICENSE','NOTICES.md'):shutil.copyfile(src/f,res/f)
        kit=res/'Kit'
        shutil.copytree(src/'Kit',kit,ignore=shutil.ignore_patterns('Source','.DS_Store','*.tmp','__pycache__'),copy_function=shutil.copy)
        co=kit/'Components'
        payload=co/gm/'Payload'
        def sign(part,ent=False):
            args=['/usr/bin/codesign','--force','--sign',identity,'--options','runtime',
                  '--timestamp=none' if identity=='-' else '--timestamp']
            if ent:args+=['--entitlements',src/'input.plist']
            run(*args,part);verify(part)
        def binary(file,target,univ=False):
            archs=['arm64','x86_64'] if univ else ['arm64']
            images=[]
            for arch in archs:
                obj=work/(file.stem+'-'+arch)
                compile_file(file,obj,arch,minimum_os)
                images.append(obj)
            universal(images,target)
        def bundle(kind,folder,file,univ=False):
            data=plistlib.loads((src/(kind+'.plist')).read_bytes())
            if data['CFBundleShortVersionString']!=dict(panel=version,session='0.3.7',monitor='0.3.7',banner='0.3.1')[kind]:raise ValueError('version')
            if data['LSMinimumSystemVersion']!=minimum_os:raise ValueError('deployment target')
            exe=folder/'Contents/MacOS'/data['CFBundleExecutable']
            exe.parent.mkdir(parents=True)
            (folder/'Contents/Info.plist').write_bytes(plistlib.dumps(data))
            binary(file,exe,univ)
            if kind!='panel':sign(folder,kind=='monitor')
            return sha(exe)
        gsrc=comp/gm/'Source'
        tags={}
        binary(comp/'Source/single.c',co/'SingleOutput',True)
        sign(co/'SingleOutput')
        tags['OUTPUT']=sha(co/'SingleOutput')
        tags['MONITOR']=bundle('monitor',co/'Live AirPods.app',comp/'Source/handoff.c',True)
        tags['BANNER']=bundle('banner',payload/'Live Banner Filter.app',gsrc/'banners.c')
        tags['SESSION']=bundle('session',payload/'Live Session.app',gsrc/'windowless.c')
        binary(gsrc/'control.c',payload/'Watcher')
        sign(payload/'Watcher')
        tags['WATCHER']=sha(payload/'Watcher')
        auth=payload/'auth.applescript'
        policy=(payload/'Policy.sh').read_text().rstrip('\n').replace('\\','\\\\').replace('"','\\"').replace('\n','\\n')
        auth.write_text(auth.read_text().replace('@FIXED_POLICY@',policy))
        tags['AUTH']=sha(auth)
        for f in kit.rglob('*'):
            if f.suffix not in ('.command','.zsh','.sh'):continue
            s=f.read_text()
            for k,v in tags.items():s=s.replace('@'+k+'@',v)
            if re.search('@[A-Z_]+@',s):raise ValueError(f.name)
            f.write_text(s);f.chmod(0o755)
            run('/bin/sh' if f.suffix=='.sh' else '/bin/zsh','-n',f)
        guard=app/'Contents/Helpers/RouteGuard'
        guard.parent.mkdir(exist_ok=True)
        binary(comp/'Source/guard.c',guard)
        sign(guard)
        bundle('panel',app,comp/'Source/Launcher.c',True)
        sign(app)
        if test:
            for check in ('lifecycle.py','addon.py','filter.py','quick.py','menubar.py'):
                run(sys.executable,'-I','-B',src/'checks'/check,co)
            run(sys.executable,'-I','-B',src/'checks/lifecycle.py',co,'--journey')
            run(sys.executable,'-I','-B',src/'checks/lifecycle.py',co,'--sonoma')
            for template in sorted(kit.rglob('*.applescript')):
                run('/usr/bin/osacompile','-o',work/(template.stem+'.scpt'),template)
        for leaf in ('LICENSE','PRIVACY.md','SECURITY.md','NOTICES.md'):
            if (src/leaf).is_file():shutil.copyfile(src/leaf,stage/leaf)
        (stage/'Build.txt').write_text('Headphone Relay '+version+'\n'+('Ad hoc signed experimental build. Apple has not verified the developer or notarized this app.' if identity=='-' else 'Developer ID build. Check the Apple ticket before distribution.')+'\n')
        stage.rename(out)
    print('Built',out)
if __name__=='__main__':
    args=argparse.ArgumentParser()
    args.add_argument('destination',type=Path)
    args.add_argument('--identity',default='-')
    options=args.parse_args()
    build(options.destination.absolute(),options.identity)
