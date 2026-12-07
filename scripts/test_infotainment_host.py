#!/usr/bin/env python3
"""Host-only regression: C dashboard stubs and wire smoke, not a firmware/APK build."""
from pathlib import Path
import shutil, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
cc=shutil.which('gcc') or shutil.which('clang')
if not cc: raise SystemExit('Install gcc or clang to run host C tests.')
h=root/'stm32h7b3_dk_app'; common=root/'common'; a=root/'android/RideCast-Android/app/src/main/java/com/ridecast/gpssender'
def run(args): subprocess.run([str(x) for x in args],check=True,cwd=root)
with tempfile.TemporaryDirectory() as tmp:
    d=Path(tmp)
    for name in ('check','check_sim','check_info'):
        exe=d/(name+'.exe'); args=[cc,'-std=gnu11','-I'+str(h/'tests/ui_host'),'-I'+str(h/'src'),'-I'+str(common),h/'tests/ui_host'/f'{name}.c',h/'src/host_nav.c']
        if name=='check_sim':args+=['-DCONFIG_RIDECAST_SIMULATION=1',h/'src/simulation.c']
        run(args+['-o',exe]);run([exe])
    exe=d/'protocol.exe';run([cc,'-std=c11','-I'+str(common),root/'esp_common/tests/protocol_test.c','-o',exe]);run([exe])
    if shutil.which('kotlinc') and shutil.which('java'):
        jar=d/'wire.jar';run(['kotlinc',a/'infotainment/InfoWire.kt',root/'scripts/map_tests/InfoWireSmoke.kt','-include-runtime','-d',jar]);run(['java','-jar',jar])
    else: print('Kotlin wire smoke skipped: kotlinc/java not installed')
