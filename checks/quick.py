"""Isolated check for Switch.command. launchctl, codesign, the temp folder and Power.command are stubs;
every trial runs in a disposable HOME. Usage: python3 -I -B quick.py [folder containing Switch.command]"""
from pathlib import Path
import tempfile,hashlib,subprocess as sp,sys,fcntl,plistlib,os
here=Path(__file__).resolve().parent
src=Path(sys.argv[1]) if len(sys.argv)>1 else (here if (here/'Switch.command').exists() else here.parent/'Kit/Components')
GM,BF,ST='local.hr-universal-game-mode','local.hr-universal-banner-filter','local.hr-universal-stereo'
def sha(f):return hashlib.sha256(f.read_bytes()).hexdigest()
def put(f,s,mode=0o755):
    f.parent.mkdir(parents=True,exist_ok=True);f.write_text(s);f.chmod(mode)
SERVICE=r'''#!/bin/zsh -f
set -eu
s=$HOME/svc
print -r -- "$*" >>"$HOME/calls"
prog(){ case $1 in
 (local.hr-universal-stereo) print -r -- "$HOME/Library/Application Support/Headphone Relay Universal/Live AirPods.app/Contents/MacOS/LiveAirPods" ;;
 (local.hr-universal-game-mode) print -r -- "$HOME/Library/Application Support/Headphone Relay Universal Game Mode/Watcher" ;;
 (local.hr-universal-banner-filter) print -r -- "$HOME/Library/Application Support/Headphone Relay Universal Game Mode/Live Banner Filter.app/Contents/MacOS/BannerGuard" ;;
 (*) exit 99 ;;
esac; }
case $1 in
 (print) l=${2##*/}; [[ -f $s/$l.loaded ]] || exit 113
   if [[ -s $s/$l.loaded ]]; then print -r -- "program = $(<$s/$l.loaded)"; else print -r -- "program = $(prog $l)"; fi
   print '	state = running'; print '	pid = 4242' ;;
 (print-disabled) print 'disabled services = {'
   for f in $s/*.disabled(N); do print -r -- $'\t'"\"${${f:t}%.disabled}\" => disabled"; done; print '}' ;;
 (disable) : >"$s/${2##*/}.disabled" ;;
 (enable) /bin/rm -f "$s/${2##*/}.disabled" ;;
 (bootstrap) l=${${3:t}%.plist}; [[ -f $3 && ! -e $s/$l.disabled && ! -e $s/$l.loaded ]] || exit 5; : >"$s/$l.loaded" ;;
 (bootout) l=${2##*/}; [[ $SCENARIO != stuck || $l != *banner* ]] || exit 1; /bin/rm -f "$s/$l.loaded" ;;
 (*) exit 99 ;;
esac
'''
POWER=r'''#!/bin/zsh -f
set -eu
print -r -- "power $1" >>"$HOME/calls"
a=$HOME/Library/LaunchAgents/local.hr-universal-stereo.plist
p="$HOME/Library/Application Support/Headphone Relay Universal/Paused.plist"
s=$HOME/svc/local.hr-universal-stereo
case $1 in
 (check) [[ $SCENARIO != badpower ]] ;;
 (off) if [[ -f $a ]]; then /bin/mv "$a" "$p"; fi; /bin/rm -f "$s.loaded"; : >"$s.disabled"; print 'Power: off' ;;
 (on) [[ $SCENARIO != badpower ]] || exit 2
   if [[ -f $p ]]; then /bin/mv "$p" "$a"; fi; /bin/rm -f "$s.disabled"; [[ -e $s.loaded ]] || : >"$s.loaded"; print 'Power: on' ;;
esac
'''
with tempfile.TemporaryDirectory(prefix="switch & user's ") as root:
    home=Path(root)
    env={'HOME':str(home),'PATH':'/usr/bin:/bin:/usr/sbin:/sbin','LC_ALL':'C'}
    kit=home/'Kit';kit.mkdir()
    s=(src/'Switch.command').read_text()
    for a,b in [('/bin/launchctl','"$HOME/service"'),('/usr/sbin/sysctl -n hw.optional.arm64','echo 1'),('/usr/bin/sw_vers -productVersion','echo 15.0'),('/usr/bin/getconf DARWIN_USER_TEMP_DIR','"$HOME/tmpStub"'),
                ('/usr/bin/codesign','"$HOME/codesign"'),('/bin/sleep 0.2','/bin/sleep 0.01')]:
        assert a in s,a;s=s.replace(a,b)
    assert not any(t in s for t in ['/bin/launchctl','/usr/bin/getconf','/usr/bin/codesign','/usr/bin/defaults',
                                     '/usr/bin/osascript','/usr/bin/open','sudo','Undo.command','rm -'])
    put(kit/'Switch.command',s);put(kit/'Power.command',POWER);put(home/'service',SERVICE)
    put(home/'tmpStub','#!/bin/zsh -f\nprint -r -- "$HOME/tmp/"\n')
    put(home/'codesign','#!/bin/zsh -f\n[[ $SCENARIO != badsign ]]\n')
    (home/'tmp').mkdir();svc=home/'svc';svc.mkdir()
    sup=home/'Library/Application Support';agents=home/'Library/LaunchAgents';agents.mkdir(parents=True)
    d=sup/'Headphone Relay Universal';exe=d/'Live AirPods.app/Contents/MacOS/LiveAirPods';put(exe,'monitor')
    (exe.parents[1]/'Info.plist').write_bytes(plistlib.dumps({'CFBundleShortVersionString':'0.4.0'}))
    policy=kit/'Optional/Live AirPods Game Mode/Payload/Policy.sh'
    put(policy,'#!/bin/sh\necho false false\n')
    put(policy.parent/'Watcher','watcher')
    beat=home/'tmp/hr-universal-gm.state'
    def heartbeat(pid=4242,age=0):
        import time
        beat.write_text(f'{pid} {int(time.time())-age} Idle. No Game Mode request.\n')
    heartbeat()
    base=agents/(ST+'.plist');base.write_bytes(plistlib.dumps({'Label':ST,'ProgramArguments':[str(exe)]}))
    gm=sup/'Headphone Relay Universal Game Mode';watcher=gm/'Watcher';put(watcher,'watcher')
    (gm/'Live Session.app/Contents/MacOS').mkdir(parents=True)
    (gm/'original').write_text('true false\n')
    launch=gm/'Launch.plist';launch.write_bytes(plistlib.dumps({'Label':GM,'ProgramArguments':[str(watcher),str(gm/'Live Session.app')]}))
    (gm/'receipts').write_text(f'{sha(gm/"original")}  original\n{sha(launch)}  Launch.plist\n')
    gma=agents/(GM+'.plist');gma.write_bytes(launch.read_bytes())
    guard=gm/'Live Banner Filter.app/Contents/MacOS/BannerGuard';put(guard,'guard')
    bfa=agents/(BF+'.plist');bfa.write_bytes(plistlib.dumps({'Label':BF,'ProgramArguments':[str(guard),'--login']}))
    freceipt=gm/'filter-receipt';freceipt.write_text(f'{sha(guard)}  {guard}\n{sha(bfa)}  {bfa}\n')
    for l in (ST,GM,BF):(svc/(l+'.loaded')).touch()
    sw=sup/'Headphone Relay Universal Switch';mark=sw/'paused';calls=home/'calls'
    hashes={f:sha(f) for f in [gma,bfa,launch,gm/'original',freceipt,guard,watcher]}
    def run(arg,want,rc=0,scenario=''):
        if calls.exists():calls.unlink()
        r=sp.run(['/bin/zsh','-f',str(kit/'Switch.command'),arg],env={**env,'SCENARIO':scenario},text=True,capture_output=True,timeout=40)
        assert (r.returncode,r.stdout)==(rc,want+'\n'),(arg,scenario,r.returncode,r.stdout,r.stderr)
        return calls.read_text() if calls.exists() else ''
    def snap():return sorted(p.name for p in svc.iterdir()),sorted(p.name for p in agents.iterdir()),mark.exists() and mark.read_text()
    def st(l):return (svc/(l+'.loaded')).exists(),(svc/(l+'.disabled')).exists()
    run('check','on');run('bad','unknown',2);run('check','unknown',2,'badsign');run('check','unknown',2,'badpower')
    print('PASS • check reports on, refuses bad action, signature and power preflight failures')
    info=exe.parents[1]/'Info.plist'
    saved=info.read_bytes()
    info.write_bytes(plistlib.dumps({'CFBundleShortVersionString':'0.3.2'}))
    locked=snap()
    for arg in ('check','on','off','setup'):
        assert not run(arg,'unknown',6) and snap()==locked
    info.write_bytes(saved)
    for partial in (sup/'Live AirPods/auto-recording',sup/'Live AirPods/recording-mode',
                    sup/'Live AirPods Game Mode/original',sup/'Live AirPods Game Mode/Watcher',
                    agents/'local.live-airpods-game-mode.plist',agents/'local.headphonerelay.panel.plist'):
        put(partial,'preserve')
        snap_before=snap()
        for arg in ('check','on','off','setup'):
            assert not run(arg,'unknown',6) and snap()==snap_before and partial.read_text()=='preserve'
        partial.unlink()
    put(policy.parent/'Watcher','different')
    run('check','setup',4)
    assert 'power' not in run('setup','unknown',6)
    put(policy.parent/'Watcher','watcher')
    print('PASS • stable services protected and mismatched helper refused')
    heartbeat(4243);run('check','setup',4)
    heartbeat(age=60);run('check','setup',4)
    heartbeat()
    put(policy,'#!/bin/sh\necho true false\n')
    run('check','setup',4)
    assert 'power on' not in run('on','unknown',4)
    put(policy,'#!/bin/sh\necho false false\n')
    gmJob=svc/(GM+'.loaded')
    gmJob.unlink();run('check','setup',4)
    gma.unlink();run('check','setup',4)
    gma.write_bytes(launch.read_bytes());gmJob.touch()
    print('PASS • monitor alone, mismatched observer PID, stale heartbeat and changed Game Mode settings cannot qualify as On')
    s0=snap()
    rec=d/'recording-mode';rec.touch()
    for m in ('on','off','check'):assert run(m,'unknown',3)=='';assert snap()==s0
    rec.unlink()
    orig=bfa.read_bytes();bfa.write_bytes(orig+b' ')
    assert 'power' not in run('off','unknown',2);assert snap()==s0
    bfa.write_bytes(orig)
    (svc/(GM+'.loaded')).write_text('/elsewhere/Other\n')
    assert 'power' not in run('off','unknown',2);assert snap()==s0
    (svc/(GM+'.loaded')).write_text('')
    lock=home/'tmp/hr-universal-lifecycle.lock'
    with open(lock,'a') as held:
        fcntl.lockf(held,fcntl.LOCK_EX|fcntl.LOCK_NB)
        assert 'power' not in run('off','unknown',2);assert snap()==s0
        assert run('check','on')
    print('PASS • recording mode, changed receipt, foreign program and held lifecycle lock change nothing')
    c=run('off','off')
    assert 'power off' in c and f'disable gui/{os.getuid()}/{GM}' in c and f'bootout gui/{os.getuid()}/{BF}' in c
    assert not base.exists() and (d/'Paused.plist').exists() and st(GM)==st(BF)==(False,True)
    assert mark.read_text()==f'{GM}\n{BF}\n' and all(sha(f)==h for f,h in hashes.items())
    run('off','off');run('check','off');assert mark.read_text()==f'{GM}\n{BF}\n'
    freceipt.write_text('changed\n')
    assert 'power' not in run('on','unknown',2);assert st(GM)==st(BF)==(False,True) and not base.exists()
    freceipt.write_text(f'{sha(guard)}  {guard}\n{sha(bfa)}  {bfa}\n')
    mark.write_text('com.other.job\n')
    assert 'power' not in run('on','unknown',2);run('check','unknown',2)
    mark.write_text(f'{GM}\n{BF}\n')
    run('on','on');assert base.exists() and st(GM)==st(BF)==(True,False) and not sw.exists()
    run('check','on');run('on','on')
    assert all(sha(f)==h for f,h in hashes.items())
    print('PASS • off pauses both jobs persistently, repeats, refuses changed receipt or record, on resumes, files intact')
    (svc/(BF+'.loaded')).unlink();(svc/(BF+'.disabled')).touch()
    run('check','on');run('off','off');assert mark.read_text()==f'{GM}\n'
    run('on','on');assert st(GM)==(True,False) and st(BF)==(False,True)
    # An external disable can coexist with a still-running job.
    (svc/(BF+'.loaded')).touch()
    run('off','off')
    assert mark.read_text()==f'{GM}\n' and st(BF)==(False,True)
    run('on','on')
    assert st(BF)==(False,True)
    (svc/(BF+'.disabled')).unlink();(svc/(BF+'.loaded')).touch()
    print('PASS • a job disabled by something else is neither recorded nor resumed')
    run('off','unknown',1,'stuck');assert st(BF)==(True,True) and mark.read_text()==f'{GM}\n{BF}\n'
    run('check','unknown',2);run('off','off')
    gma.unlink();bfa.unlink()
    c=run('on','unknown',4);assert st(GM)==st(BF)==(False,True) and mark.exists() and 'bootstrap' not in c and 'power on' not in c
    run('check','setup',4)
    print('PASS • stuck stop is finished by Off again. After removal, On requires setup')
