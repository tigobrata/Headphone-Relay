from pathlib import Path
import sys
import tempfile, hashlib, plistlib, subprocess as sp, shutil, os
here=Path(__file__).resolve().parent
def add(file,code):
    file.write_text('#!/bin/zsh -f\nset -eu\n'+code+'\n')
    file.chmod(0o755)
def run(action='Enable',*,fail=False,scenario=''):
    r=sp.run([kit/(action+'.command')],env={**env,'SCENARIO':scenario},text=True,capture_output=True,timeout=12)
    if fail: print(action,scenario,r.returncode,r.stderr.strip()[:360])
    if bool(r.returncode)!=fail: raise AssertionError((action,r.returncode,r.stdout,r.stderr))
    return r.stdout.strip()
def calls():
    return (home/'prompts').read_text().splitlines() if (home/'prompts').exists() else []
def prefs():
    return plistlib.loads(pref.read_bytes())
def removed():
    assert not running.exists() and not folder.exists() and not agent.exists()
    assert dict(prefs())==original and (base/'Contents/MacOS/LiveAirPods').read_bytes()==b'dummy'
with tempfile.TemporaryDirectory(prefix='install trial ') as td:
    home=Path(td)
    env={'HOME':str(home),'PATH':'/usr/bin:/bin:/usr/sbin:/sbin','LC_ALL':'C'}
    for d in ['tmp','Library/LaunchAgents','Library/Application Support']:(home/d).mkdir(parents=True)
    kit=home/'trial kit'
    shutil.copytree(Path(sys.argv[1])/'Optional/Live AirPods Game Mode',kit)
    folder=home/'Library/Application Support/Live AirPods Game Mode'
    agent=home/'Library/LaunchAgents/local.live-airpods-game-mode.plist'
    running=home/'running'
    base=home/'Library/Application Support/Live AirPods/Live AirPods.app'
    pref=home/'dummy.plist'
    original={'unrelated':'ok','inputFocusRequirementEnabled':True}
    pref.write_bytes(plistlib.dumps(original))
    p=kit/'Payload'
    add(p/'archStub','echo 1')
    add(p/'tmpStub','echo "$HOME/tmp/"')
    add(p/'serviceStub',r'''
case "$1" in
 print) if [[ "$2" == */local.live-airpods-stereo ]]; then exit 0; fi
        if [[ "$2" == */local.live-airpods-banner-filter ]]; then exit 1; fi
        [[ -f "$HOME/running" ]] || exit 1
        print "program = $HOME/Library/Application Support/Live AirPods Game Mode/Watcher"
        print 'state = running' ;;
 bootstrap) [[ "$SCENARIO" != failedStart && -f "$3" ]] || exit 1
        /usr/bin/touch "$HOME/running" ;;
 bootout) [[ "$SCENARIO" != failedStop ]] || exit 1
        /bin/unlink "$HOME/running" ;;
 *) exit 2 ;;
esac''')
    add(p/'authStub',r'''
echo "$4" >>"$HOME/prompts"
[[ "$SCENARIO" != cancel ]] || exit 1
/bin/sh -c "$3" trial "$4" "$5" "$6"''')
    add(p/'preferencesStub',r'''
[[ "$2" == "$HOME/dummy" ]] || exit 10
case "$1" in
 write) /usr/bin/plutil -replace "$3" -bool "$5" "$2.plist" ;;
 delete) /usr/bin/plutil -remove "$3" "$2.plist" ;;
 *) exit 7 ;;
esac''')
    prefsScript=p/'Policy.sh'
    setup=p/'Setup.zsh'
    prev=hashlib.sha256(prefsScript.read_bytes()).hexdigest()
    new=prefsScript.read_text().replace('/Library/Preferences/com.apple.gamepolicyd','"$HOME/dummy"').replace('/usr/bin/defaults','./preferencesStub')
    prefsScript.write_text(new)
    code=setup.read_text().replace(prev,hashlib.sha256(prefsScript.read_bytes()).hexdigest()).replace('/usr/sbin/sysctl','./archStub').replace('/usr/bin/getconf','./tmpStub').replace('/bin/launchctl','./serviceStub').replace('/usr/bin/osascript','./authStub').replace('/bin/sleep 1','/bin/sleep 0.01')
    for item in ['/bin/launchctl','/usr/bin/osascript','/usr/bin/defaults','/Library/Preferences/','/usr/bin/getconf']:
        assert item not in code+new
    setup.write_text(code)
    script=p/'Filter.zsh'
    mock=script.read_text().replace('/bin/launchctl','./serviceStub').replace('/usr/bin/getconf','./tmpStub').replace('/usr/bin/open','/usr/bin/false')
    assert '/bin/launchctl' not in mock and '/usr/bin/getconf' not in mock
    script.write_text(mock)
    assert '/usr/bin/osascript' not in code
    run(fail=True)
    assert not calls()
    (base/'Contents/MacOS').mkdir(parents=True)
    binary=base/'Contents/MacOS/LiveAirPods'
    binary.write_bytes(b'dummy');binary.chmod(0o755)
    (base/'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleShortVersionString':'0.2.2'}))
    run(fail=True,scenario='cancel')
    assert calls()==['enable']
    removed()
    run(fail=True,scenario='failedStart')
    assert calls()==['enable','enable','undo']
    removed()
    run()
    assert prefs()==dict(original,fullscreenRequirementEnabled=False,inputFocusRequirementEnabled=False)
    assert running.is_file() and (folder/'original').read_text()=='x true\n'
    pl=plistlib.loads(agent.read_bytes())
    assert pl['Label']=='local.live-airpods-game-mode' and pl['KeepAlive'] and pl['RunAtLoad']
    assert pl['ProgramArguments']==[str(folder/'Watcher'),str(folder/'Live Session.app')]
    recovery=folder/'Recovery'
    assert (recovery/'Undo.command').is_file()
    for entry in ['Setup.zsh','Policy.sh','auth.applescript','Filter.zsh']:
        assert (recovery/'Payload'/entry).read_bytes()==(p/entry).read_bytes()
    snap=calls()
    assert 'Already enabled' in run() and snap==calls()
    savedKit=kit
    for stub in p.glob('*Stub'):
        shutil.copy2(stub,recovery/'Payload'/stub.name)
    kit=recovery
    run('Undo',fail=True,scenario='failedStop')
    assert running.exists() and (folder/'original').is_file()
    run('Undo',fail=True,scenario='cancel')
    assert not running.exists() and not agent.exists() and (folder/'original').is_file()
    run('Undo')
    removed()
    kit=savedKit
    run('Undo')
    removed()
    print('PASS • isolated setup, dependency, canceled authorization, launch failure and rollback, Enable twice, login paths, failed stop, canceled Undo, retry and repeat')
    snap=calls()
    original.update(fullscreenRequirementEnabled=False,inputFocusRequirementEnabled=False)
    pref.write_bytes(plistlib.dumps(original))
    run()
    run('Undo')
    removed()
    assert calls()==snap
    print('PASS • preconfigured preferences do not request elevation or lose their values')
    run()
    # Another account restores the global settings before this user opts out.
    prior=original.copy()
    original.update(fullscreenRequirementEnabled=True,inputFocusRequirementEnabled=True)
    pref.write_bytes(plistlib.dumps(original))
    run('Undo')
    removed()
    assert calls()==snap
    print('PASS • another account restored the global game settings first')
    original=prior
    pref.write_bytes(plistlib.dumps(original))
    saved=folder/'Before-0.1.1.demo';saved.mkdir(parents=True)
    (saved/'known').write_text('kept')
    run('Undo')
    assert (saved/'known').read_text()=='kept'
    run()
    run('Undo');removed()
    assert len(list(home.rglob('known')))==1
    print('PASS • old add-on backups survive removal and reinstall')
