"""Dominion Wars as the launcher sees it: status, preparation and start-up.

The shell entry points stay the only way the game is started, so a session the
launcher opens and one a developer opens from a terminal are the same session.
"""
import importlib.util
import json
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROFILE = json.loads((HERE / 'profile.json').read_text())
# Exit codes of runtime/cli.py, repeated here so a profile needs no import of it.
NOT_PREPARED, NO_DUMP, WRONG_DUMP, MISSING_DEPENDENCY, FAILED = 4, 10, 11, 12, 14


def _disc():
    spec = importlib.util.spec_from_file_location('dominion_prepare', HERE / 'prepare.py')
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def _missing():
    return [name for name in PROFILE['requires']['commands'] if not shutil.which(name)]


def status(context):
    install = context.install
    adapter, data = install / 'dominion', install / 'rs/bolts/ds9blt.blt'
    installed = adapter.is_file() and data.is_file()
    saves = sorted(path.name for path in (install / 'saves').glob('*.sav')) if installed else []
    return {
        'installed': installed,
        'playable': installed and (install / 'renderer').is_file(),
        'keeps_release': (install / _disc().EXECUTABLE).is_file(),
        'needs_dump': not installed,
        'saves': len(saves),
        'missing': _missing(),
    }


def prepare(context):
    disc = _disc()
    state = status(context)
    if state['installed']:
        context.note('The game is already prepared.')
        if state['keeps_release']:
            context.stage('link', 0.0)
            disc.update(context.install, context.stage)
        return
    missing = _missing()
    if missing:
        context.fail(MISSING_DEPENDENCY, 'Missing on this system: ' + ', '.join(missing))
    if context.dump is None:
        context.fail(NO_DUMP, f"Point at the {PROFILE['edition']} disc image: {PROFILE['dump']['hint']}")
    context.stage('verify', 0.0)
    try:
        disc.prepare(context.dump, context.install, report=context.stage)
    except disc.Unsupported as error:
        context.fail(WRONG_DUMP, str(error))
    except subprocess.CalledProcessError as error:
        context.fail(FAILED, f'{error.cmd[0]} failed while preparing the game')


def _session(context, script, *flags):
    if not status(context)['installed']:
        context.fail(NOT_PREPARED, 'Prepare the game from its disc image first.')
    environment = {'RETROPRISM_HOME': str(context.home)}
    if context.options.get('gl33'):
        environment['DW_GL33'] = '1'
    argv = ['/bin/bash', str(HERE / script)]
    if context.options.get('hd'):
        argv.append('--hd-all')
    if context.options.get('legacy-fleet'):
        argv.append('--legacy')
    return {'argv': argv + list(flags), 'environment': environment, 'directory': HERE}


def play(context):
    return _session(context, 'launch.sh')


def view(context):
    return _session(context, 'viewer.sh')
