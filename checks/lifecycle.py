"""Run verified payload scripts only after replacing every OS-changing endpoint.
A fresh, isolated HOME inside this test's folder holds each trial."""
from pathlib import Path
import tempfile,hashlib,subprocess as sp,shutil,os,sys,plistlib
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
here=Path(__file__).resolve().parent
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
    for f in dest.glob('*.command'):
        s=f.read_text()
        s=s.replace('/bin/launchctl','"$HOME/service"').replace('/usr/bin/getconf DARWIN_USER_TEMP_DIR','"$HOME/tmpStub"').replace('/bin/sleep 1','/bin/sleep 0.02').replace('/bin/sleep 0.2','/bin/sleep 0.01')
        for arg in ['--check-removal','--check','--create-output','--remove-output']:
            for file in ['"$srcexe"','"$exe"',"'Live AirPods.app/Contents/MacOS/LiveAirPods'"]:
                s=s.replace(file+' '+arg,'"$HOME/hardware" '+arg)
        assert not any(t in s for t in ['/bin/launchctl','/usr/bin/getconf','/usr/bin/defaults','/usr/bin/osascript','"$srcexe" --','"$exe" --',"MacOS/LiveAirPods' --"])
        f.write_text(s)
    put(dest/'Optional/Live AirPods Game Mode/Undo.command',r'''
print undo >>"$HOME/called"
[[ "$SCENARIO" != cancel ]] || exit 8
for item in "$HOME/addon" "$HOME/Library/LaunchAgents/local.live-airpods-banner-filter.plist"; do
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
case "$1" in
 --check) [[ "$SCENARIO" != noDriver ]] || exit 3 ;;
 --check-removal) [[ "$SCENARIO" != busy ]] || exit 10
    [[ "$SCENARIO" != missing ]] || exit 9 ;;
 --create-output) [[ "$SCENARIO" != createError ]] || exit 4; /usr/bin/touch "$HOME/bus" ;;
 --remove-output) [[ "$SCENARIO" != lostRace ]] || exit 10
   if [[ -f "$HOME/bus" ]]; then /bin/unlink "$HOME/bus"; fi ;;
 *) exit 99 ;;
esac''')
    ctrl=home/'Panel';make(Path(sys.argv[1]),ctrl)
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
    call('Install',fail=True,scenario='noDriver')
    assert not receipt.exists()
    call('Install',fail=True,scenario='createError');assert park.is_file() and not agent.exists()
    call('Install');verify(True)
    call('Install');verify(True)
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
    pause.write_text('pause\n')
    call('Manage','on');verify(True);assert not pause.exists()
    call('Manage','on');verify(True)
    print('PASS • fresh, no driver, parked retry, repeated On and Off, cancellation, recovery, no addon restart')
    pref.write_text('changed');call('Uninstall',fail=True);verify(True);pref.unlink()
    pref.symlink_to(saved/'marker');call('Uninstall',fail=True);verify(True);pref.unlink()
    pause.write_text('bad!!!');call('Uninstall',fail=True);verify(True);pause.unlink()
    orig=receipt.read_bytes();receipt.write_bytes(b'changed')
    call('Manage','off',fail=True);call('Uninstall',fail=True)
    receipt.write_bytes(orig);verify(True)
    call('Manage','off',fail=True,scenario='stuck');assert service.exists() and disabled.exists()
    call('Manage','off');verify(False)
    call('Uninstall',fail=True,scenario='lostRace');verify(False)
    pref.touch(mode=0o600);pause.write_text('pause\n')
    fixture_addon()
    sw=d.parent/'Headphone Relay Switch';sw.mkdir()
    marker=sw/'paused';marker.write_text('unknown.job\n')
    call('Uninstall',fail=True)
    assert marker.exists() and addon.exists()
    marker.write_text('local.live-airpods-game-mode\nlocal.live-airpods-banner-filter\n')
    call('Uninstall',scenario='missing')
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
