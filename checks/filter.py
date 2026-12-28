from pathlib import Path
import tempfile,hashlib,subprocess as sp,shutil,sys,plistlib
here=Path(__file__).resolve().parent
def run(action='enable',error=False):
    r=sp.run(['/bin/zsh','-f','Filter.zsh',action],cwd=payload,env={'HOME':str(home),'PATH':'/usr/bin:/bin:/usr/sbin:/sbin','LC_ALL':'C'},text=True,capture_output=True,timeout=8)
    if bool(r.returncode)!=error:raise AssertionError((action,r.returncode,r.stdout[-180:],r.stderr[-360:]))
    return r.stdout
with tempfile.TemporaryDirectory(prefix='filter mock ') as root:
    home=Path(root)
    payload=home/'Payload'
    shutil.copytree(Path(sys.argv[1])/'Optional/Live AirPods Game Mode/Payload',payload)
    d=home/'Library/Application Support/Live AirPods Game Mode'
    agents=home/'Library/LaunchAgents'
    for f in (d,agents,home/'tmp'):f.mkdir(parents=True)
    (d/'original').write_text('x false\n')
    app=d/'Live Banner Filter.app'
    exe=app/'Contents/MacOS/BannerGuard'
    receipt=d/'filter-receipt'
    agent=agents/'local.live-airpods-banner-filter.plist'
    loaded=home/'loaded'
    f=payload/'Filter.zsh'
    s=f.read_text().replace('/bin/launchctl','./mock').replace('/usr/bin/open','/usr/bin/false').replace('/usr/bin/getconf DARWIN_USER_TEMP_DIR','print -r -- "$HOME/tmp/"').replace('/bin/sleep 1','/bin/sleep 0.02')
    for unsafe in ['/bin/launchctl','/usr/bin/osascript','/usr/bin/open','/usr/bin/getconf','/usr/bin/defaults']:assert unsafe not in s
    f.write_text(s)
    f=payload/'mock'
    f.write_text(r'''#!/bin/zsh -f
set -eu
case "$1" in
 print) [[ "$2" != */local.live-airpods-game-mode ]] || exit 0
   [[ -f "$HOME/loaded" ]] || exit 1
   print "program = $(<"$HOME/loaded")"
   print "pid = 33001" ;;
 bootstrap)
   /usr/bin/plutil -extract ProgramArguments.0 raw "$3" >"$HOME/loaded"
   print 33001 >"$HOME/tmp/live-airpods-banner.lock" ;;
 bootout) /bin/unlink "$HOME/loaded" ;;
 *) exit 5 ;;
esac
''')
    f.chmod(0o755)
    run('remove')
    run();run();run('repair')
    assert receipt.is_file() and loaded.exists() and exe.exists()
    assert 'all apps' in run('check')
    saved=exe.read_bytes()
    if len(sys.argv)==3:
        prior=Path(sys.argv[2])/'Optional/Live AirPods Game Mode/Payload/Live Banner Filter.app'
        shutil.rmtree(app)
        shutil.copytree(prior,app)
        assert exe.read_bytes()!=saved
        receipt.write_bytes(sp.check_output(['/usr/bin/shasum','-a','256',exe,agent]))
        run('enable',True)
        run('repair')
        assert exe.read_bytes()==saved and loaded.exists() and 'all apps' in run('check')
        print('PASS explicit upgrade of older filter and check of new helper')
    exe.write_bytes(b'other filter')
    assert 'older or different' in run('check')
    run('enable',True);run('repair',True)
    assert exe.read_bytes()==b'other filter'
    exe.write_bytes(saved)
    assert 'all apps' in run('check')
    baseline=receipt.read_text()
    loaded.write_text('foreign service')
    run('remove',True)
    assert exe.exists() and receipt.read_text()==baseline
    loaded.write_text(str(exe))
    receipt.write_text('bad')
    run('remove',True)
    assert loaded.exists() and agent.exists()
    receipt.write_text(baseline)
    run('remove');run('remove')
    assert not any(x.exists() for x in (agent,loaded,app,receipt))
    run();loaded.unlink();agent.unlink()
    run('remove')
    assert not receipt.exists() and not app.exists()
    run();loaded.unlink();receipt.unlink()
    run('remove');assert not app.exists() and not agent.exists()
    print('PASS • filter setup, repeated launch, foreign service, changed receipt, removal while disabled and interrupted commit')
