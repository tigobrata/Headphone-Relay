"""Run verified payload scripts only after replacing every OS-changing endpoint.
A fresh, isolated HOME inside this test's folder holds each trial."""
from pathlib import Path
import tempfile,hashlib,subprocess as sp,shutil,os,sys,plistlib
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
here=Path(__file__).resolve().parent
sonoma = sys.argv[2:] == ['--sonoma']
system_version = '14.0' if sonoma else '15.0'
def put(f,s):
    f.write_text('#!/bin/zsh -f\nset -eu\n'+s+'\n')
    f.chmod(0o755)
def call(*args,fail=False,scenario='',kit=None):
    k=kit or ctrl
    r=sp.run(['/bin/zsh','-f',k/(args[0]+'.command'),*args[1:]],env={**env,'SCENARIO':scenario},text=True,capture_output=True,timeout=16)
    if bool(r.returncode)!=fail:raise AssertionError((args,scenario,r.returncode,r.stdout[-520:],r.stderr[-640:]))
    return r.stdout+r.stderr
def make(src,dest,old=False):
    shutil.copytree(src,dest)
    files=list(dest.glob('*.command'))
    if (dest/'Stage.zsh').exists():files.append(dest/'Stage.zsh')
    for f in files:
        s=f.read_text()
        s=s.replace('/bin/launchctl','"$HOME/service"').replace('/usr/bin/getconf DARWIN_USER_TEMP_DIR','"$HOME/tmpStub"').replace('/bin/sleep 1','/bin/sleep 0.02').replace('/bin/sleep 0.2','/bin/sleep 0.01')
        s=s.replace('/usr/sbin/sysctl -n hw.optional.arm64','print -r -- 1').replace('/usr/bin/sw_vers -productVersion','echo '+system_version)
        s=s.replace('"$wnew" --live-support','"$HOME/capabilityStub"')
        assert '--live-support' not in s
        s=s.replace('"$recovery" --release-automatic','"$HOME/hardware" --release-automatic')
        assert '"$recovery" --' not in s
        for arg in ['--check-removal','--check','--create-output','--remove-output']:
            for file in ['"$srcexe"','"$exe"',"'Live AirPods.app/Contents/MacOS/LiveAirPods'"]:
                s=s.replace(file+' '+arg,'"$HOME/hardware" '+arg)
        assert not any(t in s for t in ['/bin/launchctl','/usr/bin/getconf','/usr/bin/defaults','/usr/bin/osascript','"$srcexe" --','"$exe" --',"MacOS/LiveAirPods' --"])
        f.write_text(s)
    if not old:
        # Keep the actual nested setup, staging, policy readback and code
        # validation. Substitute only login services, preferences and prompts.
        p=dest/'Optional/Live AirPods Game Mode/Payload'
        policy=p/'Policy.sh'
        before=sha(policy)
        policy.write_text(policy.read_text().replace('/Library/Preferences/com.apple.gamepolicyd','"$HOME/dummy"').replace('/usr/bin/defaults','./preferencesStub'))
        setup=p/'Setup.zsh'
        code=setup.read_text().replace(before,sha(policy)).replace('/usr/sbin/sysctl -n hw.optional.arm64','print -r -- 1').replace('/usr/bin/sw_vers -productVersion','echo '+system_version)
        code=code.replace('/usr/bin/getconf DARWIN_USER_TEMP_DIR','"$HOME/tmpStub"').replace('/bin/launchctl','"$HOME/service"').replace('/usr/bin/osascript','./authStub').replace('/bin/sleep 1','/bin/sleep 0.01').replace('./Watcher --mode','true').replace('./Watcher --check','true')
        assert not any(t in code+policy.read_text() for t in ['/bin/launchctl','/usr/bin/getconf','/usr/bin/defaults','/usr/bin/osascript','/Library/Preferences/','./Watcher --'])
        setup.write_text(code)
        put(p/'authStub',r'''
print "$4" >>"$HOME/prompts"
[[ "$SCENARIO" != cancel ]] || exit 1
/bin/sh -c "$3" trial "$4" "$5" "$6"''')
        put(p/'preferencesStub',r'''
[[ "$2" == "$HOME/dummy" ]] || exit 10
case "$1" in
 write) /usr/bin/plutil -replace "$3" -bool "$5" "$2.plist" ;;
 delete) /usr/bin/plutil -remove "$3" "$2.plist" ;;
 *) exit 7 ;;
esac''')
    put(dest/'Optional/Live AirPods Game Mode/Undo.command',r'''
print undo >>"$HOME/called"
[[ "$SCENARIO" != cancel ]] || exit 8
if [[ -d "$HOME/Library/Application Support/Live AirPods Game Mode" ]]; then
    /bin/mv "$HOME/Library/Application Support/Live AirPods Game Mode" "$(/usr/bin/mktemp -d "$HOME/saved.XXXXXXXX")/"
fi
for item in "$HOME/Library/LaunchAgents/local.live-airpods-game-mode.plist" "$HOME/addon" "$HOME/Library/LaunchAgents/local.live-airpods-banner-filter.plist"; do
 if [[ -f "$item" ]]; then /bin/unlink "$item"; fi
done''')
def verify(online):
    assert (service.is_file(),agent.is_file(),park.is_file())==(online,online,not online)
    assert disabled.exists()!=online
    a=agent if online else park
    assert receipt.read_text()==f'{sha(exe)}  {exe}\n{sha(a)}  {agent}\n'
    assert plistlib.loads(a.read_bytes())['ProgramArguments']==[str(exe)]
def fixture_addon():
    addon.touch()
    filterfile.touch()
with tempfile.TemporaryDirectory(prefix="suite & user's ") as root:
    home=Path(root)
    env={'HOME':str(home),'PATH':'/usr/bin:/bin:/usr/sbin:/sbin','LC_ALL':'C'}
    (home/'dummy.plist').write_bytes(plistlib.dumps({'inputFocusRequirementEnabled':True}))
    tmp=home/'tmp';tmp.mkdir()
    d=home/'Library/Application Support/Live AirPods';d.parent.mkdir(parents=True)
    label='local.live-airpods-stereo'
    agent=home/('Library/LaunchAgents/'+label+'.plist');agent.parent.mkdir()
    park=d/'Paused.plist'
    exe=d/'Live AirPods.app/Contents/MacOS/LiveAirPods'
    pref=d/'prefer-internal-mic'
    pause=tmp/'live-airpods-monitor.pause'
    state=tmp/'live-airpods-monitor.state'
    receipt=d/'installed-by-live-airpods'
    service=home/'active';disabled=home/'disabled';bus=home/'bus';addon=home/'addon'
    filterfile=agent.parent/'local.live-airpods-banner-filter.plist'
    put(home/'tmpStub','echo "$HOME/tmp/"')
    put(home/'service',r'''
if [[ "$1" == print-disabled ]]; then
    if [[ -f "$HOME/gmdisabled" ]]; then print '"local.live-airpods-game-mode" => disabled'; fi
    exit 0
fi
if [[ "$1" == bootstrap && "$3" == */local.live-airpods-game-mode.plist ]]; then
    [[ -f "$3" && ! -f "$HOME/gmdisabled" ]] || exit 5
    if [[ "$SCENARIO" == gmFail && ! -f "$HOME/gmfailed" ]]; then /usr/bin/touch "$HOME/gmfailed"; exit 5; fi
    /usr/bin/touch "$HOME/addon"
    print "18882 $(/bin/date +%s) Idle. No Game Mode request." >"$HOME/tmp/live-audio-gm.state"
    exit 0
fi
if [[ "$2" == */local.live-airpods-game-mode ]]; then
    case "$1" in
    print) [[ -f "$HOME/addon" ]] || exit 1
        print "program = $HOME/Library/Application Support/Live AirPods Game Mode/Watcher"
        print 'state = running';print 'pid = 18882';exit 0 ;;
    bootout) /bin/unlink "$HOME/addon";exit 0 ;;
    disable) /usr/bin/touch "$HOME/gmdisabled";exit 0 ;;
    enable) if [[ -f "$HOME/gmdisabled" ]]; then /bin/unlink "$HOME/gmdisabled"; fi ;;
    esac
fi
if [[ "$1" == print && "$2" != */local.live-airpods-stereo ]]; then
 [[ "$2" == */local.live-airpods-game-mode && -f "$HOME/addon" ]] || exit 1
 exit 0
fi
case "$1" in
 print) [[ -f "$HOME/active" ]] || exit 1
        print "program = $HOME/Library/Application Support/Live AirPods/Live AirPods.app/Contents/MacOS/LiveAirPods"
        print 'state = running'
        print "pid = $(<"$HOME/active")" ;;
 bootstrap) [[ ! -e "$HOME/disabled" && -f "$3" ]] || exit 5
        if [[ "$SCENARIO" == failBoot && ! -f "$HOME/failed" ]]; then /usr/bin/touch "$HOME/failed"; exit 5; fi
        print 18881 > "$HOME/active"
        print '18881 idle, AirPods released\nsource=0 output=0 keep=0 inputBlocks=0' >"$HOME/tmp/live-airpods-monitor.state" ;;
 disable) /usr/bin/touch "$HOME/disabled" ;;
 enable) if [[ "$2" != */local.live-airpods-stereo ]]; then
            print -r -- "$2" >>"$HOME/enabled-addons"
            exit 0
         fi
         if [[ -f "$HOME/disabled" ]]; then /bin/unlink "$HOME/disabled"; fi ;;
 bootout) [[ "$SCENARIO" != stuck ]] || exit 1
          /bin/unlink "$HOME/active" ;;
 *) exit 99 ;;
esac''')
    put(home/'hardware',r'''
print -r -- "$1" >>"$HOME/hardwareCalls"
case "$1" in
 --release-automatic) /bin/unlink "$HOME/Library/Application Support/Live AirPods/auto-recording" ;;
 --check) [[ "$SCENARIO" != noDriver ]] || exit 3 ;;
 --check-removal) [[ "$SCENARIO" != busy ]] || exit 10
    [[ "$SCENARIO" != missing ]] || exit 9 ;;
 --create-output) [[ "$SCENARIO" != createError ]] || exit 4; /usr/bin/touch "$HOME/bus" ;;
 --remove-output) [[ "$SCENARIO" != lostRace ]] || exit 10
   if [[ -f "$HOME/bus" ]]; then /bin/unlink "$HOME/bus"; fi ;;
 *) exit 99 ;;
esac''')
    ctrl=home/'Components';make(Path(sys.argv[1]),ctrl)
    put(home/'capabilityStub','print check >>"$HOME/capabilityCalls"\n[[ "$SCENARIO" != missingMetadata ]]')
    if sonoma:
        switch=ctrl/'Switch.command'
        setup=ctrl/'Optional/Live AirPods Game Mode/Payload/Setup.zsh'
        for script in (switch,setup):
            saved=script.read_text()
            for find,change,reason in [('echo 14.0','echo 13.6.1','Sonoma'),('echo 14.0','echo broken','Sonoma'),
                                      ('$(print -r -- 1','$(print -r -- 0','Apple silicon')]:
                assert saved.count(find)==1,(script,find,saved.count(find))
                script.write_text(saved.replace(find,change))
                assert reason in call('Switch','native',fail=True)
                assert not (home/'prompts').exists() and not addon.exists() and not d.exists()
                script.write_text(saved)
        call('Switch','native',scenario='noDriver')
        assert not (home/'capabilityCalls').exists()
        for operation in ('live-only','add'):
            assert 'Core Audio cannot identify' in call('Switch',operation,scenario='missingMetadata',fail=True)
            assert call('Switch','status').strip()=='on automatic native'
            assert not (home/'hardwareCalls').exists() and not d.exists()
        assert (home/'prompts').read_text().splitlines()==['enable']
        call('Switch','off')
        assert call('Switch','status').strip()=='off automatic native'
        call('Switch','on')
        call('Switch','add')
        assert (home/'capabilityCalls').read_text().splitlines()==['check']*3
        assert call('Switch','status').strip()=='on automatic live'
        verify(True)
        call('Switch','off')
        verify(False)
        call('Uninstall')
        assert not addon.exists() and not service.exists() and not bus.exists()
        print('PASS Sonoma native, gating, no metadata, Live retry, Off and removal')
        sys.exit(0)
    if len(sys.argv)>2 and sys.argv[2]=='--journey':
        mode=d.parent/'Headphone Relay Switch/mode'
        prompts=home/'prompts'
        gm=d.parent/'Live AirPods Game Mode'
        def status(expected):
            # A real observer refreshes this heartbeat. The fixture has no running processes.
            if addon.exists():(tmp/'live-audio-gm.state').write_text(f'18882 {int(__import__("time").time())} Idle. No Game Mode request.\n')
            assert (out:=call('Switch','status').strip())==expected,(out,expected)
        agent.parent.rmdir()
        assert 'Canceled' in call('Switch','native',fail=True,scenario='cancel')
        assert not addon.exists() and not gm.exists() and not d.exists()
        assert not (home/'hardwareCalls').exists()
        call('Switch','native',scenario='noDriver')
        status('on automatic native')
        assert not d.exists() and not service.exists() and not bus.exists() and not (home/'hardwareCalls').exists()
        assert prompts.read_text().splitlines()==['enable','enable']
        call('Switch','ableton',fail=True)
        status('on automatic native')
        call('Switch','universal')
        status('on universal native')
        call('Switch','off')
        status('off universal native')
        call('Switch','automatic')
        status('off automatic native')
        call('Switch','on',scenario='noDriver')
        status('on automatic native')
        assert not d.exists() and not (home/'hardwareCalls').exists()
        assert 'BlackHole 2ch' in call('Switch','add',fail=True,scenario='noDriver')
        status('on automatic native')
        assert not d.exists() and prompts.read_text().splitlines()==['enable','enable']
        print('PASS • first launch, cancelled approval, no driver, no audio calls, mode and Off persist, optional driver failure preserves native')
        before=mode.read_bytes()
        for bad in [b'anything\n',b'universal\n\n',b'automatic\x00\n']:
            mode.write_bytes(bad)
            call('Switch','universal',fail=True)
            call('Uninstall',fail=True)
            assert mode.read_bytes()==bad and addon.exists()
        mode.unlink()
        sentinel=home/'sentinel';sentinel.write_bytes(before);sentinel.chmod(0o600)
        mode.symlink_to(sentinel)
        call('Switch','universal',fail=True);call('Uninstall',fail=True);mode.unlink()
        os.link(sentinel,mode)
        call('Switch','universal',fail=True);call('Uninstall',fail=True);mode.unlink()
        assert sentinel.read_bytes()==before
        mode.write_bytes(before);mode.chmod(0o600)
        call('Switch','off')
        call('Uninstall',scenario='busy')
        assert not addon.exists() and not mode.exists() and not (home/'gmdisabled').exists()
        assert not d.exists() and not disabled.exists()
        print('PASS • malformed, linked and multiply linked mode records refused, native-only uninstaller skips hardware and clears Off')
        call('Switch','native')
        call('Switch','add',fail=True,scenario='createError')
        status('on automatic native')
        assert not bus.exists() and not service.exists()
        assert 'still enabled' in call('Switch','add',fail=True,scenario='failBoot')
        status('on automatic native')
        assert not service.exists()
        (home/'failed').unlink()
        call('Switch','off');status('off automatic native')
        call('Switch','on');status('on automatic native')
        call('Switch','add');verify(True)
        print('PASS • failed device creation and first monitor boot preserve working Mac audio mode through retry')
        status('on automatic live')
        call('Switch','native',fail=True)
        call('Switch','ableton');verify(True);status('on ableton live')
        pause.write_text('pause\n')
        call('Switch','universal',fail=True);verify(True)
        call('Switch','off');verify(False)
        call('Switch','universal',fail=True);status('off ableton live')
        call('Switch','on');verify(True);assert not pause.exists()
        call('Switch','universal');verify(False);status('on universal live')
        assert addon.exists()
        call('Switch','automatic',fail=True,scenario='failBoot')
        status('on universal live');verify(False)
        call('Switch','off');status('off universal live');verify(False)
        call('Switch','automatic');status('off automatic live');verify(False)
        call('Switch','on');status('on automatic live');verify(True)
        call('Switch','universal');call('Switch','off');call('Switch','on')
        status('on universal live');verify(False)
        call('Switch','automatic');status('on automatic live');verify(True)
        call('Uninstall')
        assert not mode.exists() and not receipt.exists()
        call('Switch','native');call('Switch','live-only')
        status('on ableton live');verify(True)
        call('Uninstall')
        print('PASS • add Ableton in either mode, rollback on boot failure, handoff protection, parking, Off persistence and full removal')
        sys.exit(0)
    if len(sys.argv)>2:
        old=home/'Old';make(Path(sys.argv[2]),old,True)
        saved=d/'Before-0.2.2.saved';saved.mkdir(parents=True)
        (saved/'marker').write_text('unchanged')
        assert 'Existing files' in call('Install',fail=True,kit=old)
        print('CONTROL • 0.2.2 refused reinstall over just a saved version')
        renamed=d.with_name('temp');d.rename(renamed)
        call('Install',kit=old);verify(True)
        before=sha(exe)
        text=state.read_text()
        state.write_text('18881 playing\nsource=1 output=2 keep=2 inputBlocks=99\n')
        assert 'Stop Live playback' in call('Update Monitor',fail=True)
        assert sha(exe)==before
        state.write_text(text)
        assert 'ready' in call('Update Monitor','--check')
        failure=call('Update Monitor',fail=True,scenario='failBoot')
        assert 'Previous monitor restored.' in failure and 'Recovery folder' in failure,failure
        verify(True)
        assert sha(exe)==before
        call('Update Monitor');verify(True)
        assert sha(exe)!=before
        assert 'Already updated' in call('Update Monitor')
        call('Uninstall')
        for item in d.iterdir():item.rename(renamed/item.name)
        d.rmdir();renamed.rename(d)
        print('PASS • prior version, playback refusal, update failure rollback, upgrade, repeat, remove')
    else:
        saved=d/'Before-0.2.2.saved';saved.mkdir(parents=True)
        (saved/'marker').write_text('unchanged')
    agent.parent.rmdir()
    assert 'BlackHole 2ch' in call('Install',fail=True,scenario='noDriver')
    assert not receipt.exists() and not agent.parent.exists()
    call('Install',fail=True,scenario='createError');assert park.is_file() and not agent.exists()
    assert 'Canceled' in (failure:=call('Install',fail=True,scenario='cancel')),failure
    assert park.is_file() and not agent.exists() and not service.exists() and not addon.exists()
    assert 'setup' in call('Switch','check',fail=True)
    assert 'Finish setup' in call('Manage','on',fail=True)
    prompts=home/'prompts'
    assert prompts.read_text().splitlines()==['enable']
    call('Install');verify(True)
    assert addon.exists() and 'on' in call('Switch','check')
    call('Install');verify(True)
    assert prompts.read_text().splitlines()==['enable','enable']
    autoReceipt=d/'auto-recording'
    autoReceipt.touch()
    call('Switch','off');verify(False)
    assert not autoReceipt.exists()
    assert not addon.exists() and 'off' in call('Switch','check')
    call('Switch','on');verify(True)
    assert addon.exists() and prompts.read_text().splitlines()==['enable','enable']
    print('PASS • canceled approval leaves monitoring parked, setup retry starts both, Off and On need no new approval')
    # Watcher update on setup. Only this extracted Switch copy accepts a signed stand-in under the 0.2.2 digest.
    # launchctl stays the stub above, and neither Watcher is ever executed.
    gmd=d.parent/'Live AirPods Game Mode';watcher=gmd/'Watcher'
    bundled=ctrl/'Optional/Live AirPods Game Mode/Payload/Watcher'
    switch=ctrl/'Switch.command';real=switch.read_text()
    standin=sha(ctrl/'SingleOutput');old022='7b78235caa0e9c52b9cd812ea48e605c5297ecf57b56b8a2396a88dbdd4df51c'
    assert real.count(old022)==1 and sha(watcher)==sha(bundled)!=standin
    switch.write_text(real.replace(old022,standin))
    def older():
        shutil.copyfile(ctrl/'SingleOutput',watcher);watcher.chmod(0o700)
    def saves():return sorted(gmd.glob('Before-Watcher-*'))
    older()
    assert call('Switch','check',fail=True).startswith('setup\n') and 'Finish setup' in call('Switch','on',fail=True)
    idle=state.read_text()
    for busy in ['18881 playing\nsource=1 output=2 keep=2 inputBlocks=99 capture=0\n',idle.rstrip('\n')+' capture=1\n']:
        state.write_text(busy)
        assert 'Stop playback' in call('Install',fail=True)
        assert sha(watcher)==standin and not saves() and addon.exists()
    state.write_text(idle);autoReceipt.touch()
    assert 'direct route' in call('Install',fail=True)
    autoReceipt.unlink()
    assert sha(watcher)==standin and not saves() and addon.exists()
    failure=call('Install',fail=True,scenario='gmFail')
    assert 'previous Game Mode Watcher was restored' in failure,failure
    assert sha(watcher)==standin and addon.exists() and len(saves())==1;verify(True)
    (home/'gmfailed').unlink()
    assert call('Switch','check',fail=True).startswith('setup\n')
    call('Install');verify(True)
    assert sha(watcher)==sha(bundled) and call('Switch','check').startswith('on\n')
    older();call('Switch','off');verify(False)
    assert not addon.exists() and call('Switch','check',fail=True).startswith('setup\n')
    call('Install');verify(True)
    assert sha(watcher)==sha(bundled) and addon.exists() and call('Switch','check').startswith('on\n')
    assert len(saves())==3 and all(sha(f/'Watcher')==standin for f in saves())
    switch.write_text(real);older()
    assert call('Switch','check',fail=True).startswith('setup\n')
    assert 'not a build this kit can replace' in call('Install',fail=True)
    assert sha(watcher)==standin and addon.exists() and len(saves())==3
    shutil.copyfile(bundled,watcher);watcher.chmod(0o700)
    assert call('Switch','check').startswith('on\n') and prompts.read_text().splitlines()==['enable','enable']
    print('PASS • observer upgrades, protected audio and recording, rollback after failed startup, unknown build refused')
    call('Power','check')
    rmode=d/'recording-mode';rmode.write_bytes(b'pending')
    for args in [('Manage','off'),('Power','off'),('Uninstall',),('Install',),('Handoff',),('Update Monitor',)]:
        assert 'Finish recording' in call(*args,fail=True)
        verify(True)
    rmode.unlink()
    print('PASS • six conflicting actions leave an active recording mode intact')
    fixture_addon()
    call('Uninstall',fail=True,scenario='busy');verify(True)
    assert addon.exists() and filterfile.exists()
    call('Manage','off',fail=True,scenario='cancel');verify(False)
    assert addon.exists()
    call('Manage','off');verify(False)
    assert not addon.exists() and not filterfile.exists()
    call('Manage','off');verify(False)
    if (home/'failed').exists():(home/'failed').unlink()
    call('Manage','on',fail=True,scenario='failBoot');verify(False)
    call('Install',fail=True,scenario='failBoot');verify(False)
    assert not addon.exists()
    pause.write_text('pause\n')
    call('Install');verify(True);assert not pause.exists()
    call('Manage','on');verify(True)
    print('PASS • fresh, no driver, parked retry, repeated On and Off, cancellation, failed bootstrap and recovery')
    pref.write_text('changed');call('Uninstall',fail=True);verify(True);pref.unlink()
    pref.symlink_to(saved/'marker');call('Uninstall',fail=True);verify(True);pref.unlink()
    options=[d/'universal.enabled',d/'lower-latency.enabled']
    for choice in options:
        choice.symlink_to(saved/'marker')
        call('Uninstall',fail=True);verify(True);choice.unlink()
        choice.write_text('foreign')
        call('Uninstall',fail=True);verify(True);choice.unlink()
        choice.touch(mode=0o600)
    pause.write_text('bad!!!');call('Uninstall',fail=True);verify(True);pause.unlink()
    orig=receipt.read_bytes();receipt.write_bytes(b'changed')
    call('Manage','off',fail=True);call('Uninstall',fail=True)
    receipt.write_bytes(orig);verify(True)
    call('Manage','off',fail=True,scenario='stuck');assert service.exists() and disabled.exists()
    call('Manage','off');verify(False)
    call('Uninstall',fail=True,scenario='lostRace');verify(False)
    pref.touch(mode=0o600);pause.write_text('pause\n')
    fixture_addon()
    (home/'enabled-addons').write_text('')
    sw=d.parent/'Headphone Relay Switch';sw.mkdir(exist_ok=True)
    marker=sw/'paused';marker.write_text('unknown.job\n')
    call('Uninstall',fail=True)
    assert marker.exists() and addon.exists()
    marker.write_text('local.live-airpods-game-mode\nlocal.live-airpods-banner-filter\n')
    call('Uninstall',scenario='missing')
    assert not any(f.exists() for f in options)
    assert not sw.exists() and (home/'enabled-addons').read_text().splitlines()==[
        f'gui/{os.getuid()}/local.live-airpods-game-mode',f'gui/{os.getuid()}/local.live-airpods-banner-filter']
    print('PASS • removal clears only recorded pauses and preserves an unknown switch record')
    assert bus.exists() and not addon.exists() and not filterfile.exists()
    assert not any(x.exists() for x in [service,agent,park,receipt,exe,pref,pause])
    assert (saved/'marker').read_text()=='unchanged'
    call('Uninstall');call('Install');verify(True)
    call('Uninstall');assert not bus.exists()
    assert (saved/'marker').read_text()=='unchanged'
    print('PASS • busy, stopped, mismatched receipt, malformed or linked preference, stale pause, interrupted remove, foreign bus, backups, reinstall')
