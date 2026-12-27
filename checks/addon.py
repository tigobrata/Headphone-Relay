from pathlib import Path
import sys
import tempfile, hashlib, plistlib, subprocess as sp, shutil, os
here=Path(__file__).resolve().parent
PARKED='Live AirPods installation verified. Login start: off. Monitor: stopped.'
def add(file,code):
    file.write_text('#!/bin/zsh -f\nset -eu\n'+code+'\n')
    file.chmod(0o755)
def run(action='Enable',*args,fail=False,scenario=''):
    r=sp.run([kit/(action+'.command'),*args],env={**env,'SCENARIO':scenario},text=True,capture_output=True,timeout=12)
    if fail: print(action,*args,scenario,r.returncode,r.stderr.strip()[:360])
    if bool(r.returncode)!=fail: raise AssertionError((action,args,r.returncode,r.stdout,r.stderr))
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
    # Same layout as the built kit, so Payload/../../../Power.command is the mock below.
    comps=home/'trial kit/Components'
    kit=comps/'Optional/Live AirPods Game Mode'
    shutil.copytree(Path(sys.argv[1])/'Optional/Live AirPods Game Mode',kit)
    folder=home/'Library/Application Support/Headphone Relay Universal Game Mode'
    agent=home/'Library/LaunchAgents/local.hr-universal-game-mode.plist'
    running=home/'running'
    parked=home/'parked'
    ptext=home/'power.txt'
    prc=home/'power.rc'
    base=home/'Library/Application Support/Headphone Relay Universal/Live AirPods.app'
    pref=home/'dummy.plist'
    original={'unrelated':'ok','inputFocusRequirementEnabled':True}
    pref.write_bytes(plistlib.dumps(original))
    p=kit/'Payload'
    add(p/'archStub','echo 1')
    add(p/'tmpStub','echo "$HOME/tmp/"')
    add(p/'serviceStub',r'''
case "$1" in
 print) if [[ "$2" == */local.hr-universal-stereo ]]; then [[ -e "$HOME/parked" ]] && exit 1; exit 0; fi
        if [[ "$2" == */local.hr-universal-banner-filter ]]; then exit 1; fi
        [[ -f "$HOME/running" ]] || exit 1
        print "program = $HOME/Library/Application Support/Headphone Relay Universal Game Mode/Watcher"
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
    # Base-monitor preflight mock: prints power.txt, exits power.rc (default 0). Never touches the machine.
    add(comps/'Power.command',r'''
print -r -- "$*" >>"$HOME/power-calls"
[[ $# == 1 && $1 == check && -f "$HOME/power.txt" ]] || exit 2
print -r -- "$(<"$HOME/power.txt")"
[[ ! -f "$HOME/power.rc" ]] || exit "$(<"$HOME/power.rc")"''')
    def powercalls():
        return (home/'power-calls').read_text().splitlines() if (home/'power-calls').exists() else []
    prefsScript=p/'Policy.sh'
    setup=p/'Setup.zsh'
    prev=hashlib.sha256(prefsScript.read_bytes()).hexdigest()
    new=prefsScript.read_text().replace('/Library/Preferences/com.apple.gamepolicyd','"$HOME/dummy"').replace('/usr/bin/defaults','./preferencesStub')
    prefsScript.write_text(new)
    code=setup.read_text()
    for item in ['./Watcher --mode','./Watcher --check','/bin/zsh -f "$power" check','/bin/sleep 1']:
        assert item in code,item
    code=code.replace(prev,hashlib.sha256(prefsScript.read_bytes()).hexdigest()).replace('/usr/sbin/sysctl','./archStub').replace('/usr/bin/getconf','./tmpStub').replace('/bin/launchctl','./serviceStub').replace('/usr/bin/osascript','./authStub').replace('/bin/sleep 1','/bin/sleep 0.01')
    # The preflight Watcher would read the real audio devices. Keep it off the machine.
    code=code.replace('./Watcher --mode','print -r -- stub-mode').replace('./Watcher --check','print -r -- stub-check')
    for item in ['/bin/launchctl','/usr/bin/osascript','/usr/bin/defaults','/Library/Preferences/','/usr/bin/getconf','./Watcher --']:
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
    for version in ('0.2.2','0.3.2'):
        (base/'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleShortVersionString':version}))
        run(fail=True)
        assert not calls()
    (base/'Contents/Info.plist').write_bytes(plistlib.dumps({'CFBundleShortVersionString':'0.4.0'}))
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
    assert pl['Label']=='local.hr-universal-game-mode' and pl['KeepAlive'] and pl['RunAtLoad']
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
    assert not powercalls()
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

    # ---- Base monitor turned off by Headphone Relay (Power.command parked it).
    original={'unrelated':'ok','inputFocusRequirementEnabled':True}
    pref.write_bytes(plistlib.dumps(original))
    snap=calls()
    parked.touch()
    def refused(*args):
        before=powercalls()
        run('Enable',*args,fail=True)
        assert calls()==snap and dict(prefs())==original
        assert not folder.exists() and not agent.exists() and not running.exists()
        assert len(powercalls())==len(before)+1 and set(powercalls())=={'check'}
    refused();refused('--check')   # Power check refuses (no output, exit 2)
    for text in [PARKED.replace('Login start: off','Login start: on'),PARKED.replace('stopped','running (pid 7)'),
                 PARKED.replace('stopped','loaded, not running'),PARKED+'\nextra',PARKED+' ','Live AirPods is off.']:
        ptext.write_text(text)
        refused();refused('--check')
    ptext.write_text(PARKED)
    prc.write_text('2')
    refused();refused('--check')   # exact text, but a failing check
    prc.unlink()
    power=comps/'Power.command';real=comps/'Power.real'
    power.rename(real);power.symlink_to(real)
    n=len(powercalls())
    run(fail=True);run('Enable','--check',fail=True)
    assert len(powercalls())==n and calls()==snap and not folder.exists() and not agent.exists()
    power.unlink();real.rename(power)
    print('PASS • a stopped base that is not exactly verified as off is refused before any prompt or file')
    out=run('Enable','--check')
    assert 'Preflight passed' in out and 'stub-mode' in out and 'stub-check' in out
    assert calls()==snap and not folder.exists() and not agent.exists() and dict(prefs())==original
    run(fail=True,scenario='cancel')
    assert calls()==snap+['enable'];removed()
    run(fail=True,scenario='failedStart')
    assert calls()==snap+['enable','enable','undo'];removed()
    snap=calls()
    out=run()
    assert 'enabled' in out and calls()==snap+['enable'] and running.is_file()
    assert prefs()==dict(original,fullscreenRequirementEnabled=False,inputFocusRequirementEnabled=False)
    assert 'Already enabled' in run() and calls()==snap+['enable']
    # The base changes state behind setup: no prompt, nothing removed.
    ptext.write_text(PARKED.replace('stopped','running (pid 7)'))
    run(fail=True);run('Enable','--check',fail=True)
    assert calls()==snap+['enable'] and running.is_file() and (folder/'original').read_text()=='x true\n'
    ptext.write_text(PARKED)
    assert parked.exists() and set(powercalls())=={'check'}
    run('Undo')
    assert calls()==snap+['enable','undo'];removed()
    parked.unlink();ptext.unlink()
    print('PASS • verified parked base: check, cancel, failed start rollback, enable, repeat, changed base and removal')

    # ---- Retry after the global keys were restored externally while the observer kept running.
    snap=calls();pn=len(powercalls())
    run()
    assert calls()==snap+['enable']
    keep=['original','receipts','Launch.plist']
    receipt={f:(folder/f).read_bytes() for f in keep};login=agent.read_bytes()
    def intact():
        assert {f:(folder/f).read_bytes() for f in keep}==receipt and agent.read_bytes()==login and running.is_file()
    pref.write_bytes(plistlib.dumps(original))   # back to the recorded originals: x true
    out=run('Enable','--check')
    assert 'Preflight passed' in out and 'stub-mode' not in out
    assert calls()==snap+['enable'] and dict(prefs())==original;intact()
    run(fail=True,scenario='cancel')
    assert calls()==snap+['enable']*2 and dict(prefs())==original;intact()
    out=run()
    assert 'enabled again' in out and calls()==snap+['enable']*3;intact()
    assert prefs()==dict(original,fullscreenRequirementEnabled=False,inputFocusRequirementEnabled=False)
    assert 'Already enabled' in run() and calls()==snap+['enable']*3;intact()
    # A foreign change (neither the originals nor the enabled values) is never overwritten.
    for foreign in [dict(original,fullscreenRequirementEnabled=True,inputFocusRequirementEnabled=False),
                    dict(original,fullscreenRequirementEnabled=False),
                    dict(original,inputFocusRequirementEnabled=False)]:
        pref.write_bytes(plistlib.dumps(foreign))
        run(fail=True);run('Enable','--check',fail=True)
        assert dict(prefs())==foreign and calls()==snap+['enable']*3;intact()
    # Restored keys but the observer is not running: no prompt, files kept.
    pref.write_bytes(plistlib.dumps(original))
    running.unlink()
    run(fail=True);run('Enable','--check',fail=True)
    assert calls()==snap+['enable']*3 and dict(prefs())==original and not running.exists()
    running.touch();intact()
    # Values already equal the originals, so Reset setup restores without a prompt.
    run('Undo')
    assert calls()==snap+['enable']*3;removed()
    assert len(powercalls())==pn   # a loaded base never consults Power.command
    print('PASS • retry with restored keys: check, cancel, one guarded prompt, receipt unchanged, foreign change and stopped observer refused')
