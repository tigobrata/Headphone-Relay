"""Test persistence and removal using a private home, never a real login job."""
from pathlib import Path
import tempfile, os, subprocess as sp, sys, plistlib
kit=Path(sys.argv[1])
code=(kit/'MenuBar.zsh').read_text()
assert 'launchctl' not in code and 'osascript' not in code
with tempfile.TemporaryDirectory(prefix="panel & user's ") as temp:
    root=Path(temp).resolve()
    home=root/'home'
    agents=home/'Library/LaunchAgents'
    agents.mkdir(parents=True)
    env={'HOME':str(home),'PATH':'/usr/bin:/bin:/usr/sbin:/sbin'}
    app=home/'Applications/Headphone Relay Universal.app'
    cmd=app/'Contents/Resources/Kit/Components/MenuBar.zsh'
    cmd.parent.mkdir(parents=True)
    exe=app/'Contents/MacOS/LiveAirPodsSetup'
    exe.parent.mkdir();exe.touch(mode=0o755)
    name='local.headphonerelay.universal'
    info=app/'Contents/Info.plist';info.write_bytes(plistlib.dumps({'CFBundleIdentifier':name}))
    entry=agents/(name+'.plist')
    cmd.write_text(code.replace('/usr/bin/codesign','/usr/bin/true'))
    def check(arg,fail=False,target=cmd):
        r=sp.run(['/bin/zsh','-f',str(target),arg],env=env,capture_output=True,timeout=10)
        assert bool(r.returncode)==fail,(arg,r.returncode,r.stdout,r.stderr)
    check('install',target=kit/'MenuBar.zsh')
    assert not entry.exists()
    check('check');check('bad',True);check('install')
    original=entry.read_bytes()
    assert plistlib.loads(original)==dict(Label=name,ProgramArguments=['/usr/bin/open','-g',str(app),'--args','--menu-bar'],LimitLoadToSessionType='Aqua',RunAtLoad=True)
    assert entry.stat().st_mode&0o077==0
    check('install');check('check');assert entry.read_bytes()==original
    check('remove');check('remove');assert not entry.exists()
    private=root/'untouched';private.write_text('other')
    entry.symlink_to(private)
    for act in ('install','check','remove'):check(act,True)
    assert private.read_text()=='other';entry.unlink()
    entry.write_text('foreign')
    for act in ('install','check','remove'):check(act,True)
    assert entry.read_text()=='foreign'
    entry.unlink();check('install')
    altered=plistlib.loads(original);altered['KeepAlive']=True
    entry.write_bytes(plistlib.dumps(altered));check('remove',True)
    assert entry.exists()
    print('PASS • menu bar login path, idempotent install, matching removal, no temporary launch, foreign, modified and linked items protected')
