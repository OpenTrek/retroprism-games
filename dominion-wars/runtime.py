"""Dominion Wars as the launcher sees it: status, preparation and start-up.

The shell entry points stay the only way the game is started, so a session the
launcher opens and one a developer opens from a terminal are the same session.
"""
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROFILE = json.loads((HERE / 'profile.json').read_text())
# Exit codes of runtime/cli.py, repeated here so a profile needs no import of it.
# Left behind once every HD pack has been built.
BAKED = 'materials/.complete'
NOT_PREPARED, NO_DUMP, WRONG_DUMP, MISSING_DEPENDENCY, FAILED = 4, 10, 11, 12, 14


def _disc():
    spec = importlib.util.spec_from_file_location('dominion_prepare', HERE / 'prepare.py')
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return module


def _missing():
    if _disc().PREBUILT.is_dir():
        return []
    return [name for name in PROFILE['requires']['commands'] if not shutil.which(name)]


def status(context):
    install = context.install
    adapter, data = install / 'dominion', install / 'rs/bolts/ds9blt.blt'
    installed = adapter.is_file() and data.is_file()
    saves = sorted(path.name for path in (install / 'saves').glob('*.sav')) if installed else []
    # The HD packs are built once from the player's own textures, which takes a
    # while: doing it at preparation keeps it out of the way of starting a game.
    # The viewer builds a few on its own, so a folder of materials proves nothing.
    baked = (install / BAKED).is_file()
    update = {'available': False}
    if installed and not baked and (context.options.get('hd') or context.options.get('dev')):
        update = {'available': True, 'reason': 'hd-materials'}
    return {
        'installed': installed,
        'playable': installed and (_disc().PREBUILT.is_dir() or (install / 'renderer').is_file()),
        'keeps_release': (install / _disc().EXECUTABLE).is_file(),
        'needs_dump': not installed,
        'saves': len(saves),
        'missing': _missing(),
        'update': update,
    }


def _legacy(context):
    """Where the replacement hulls come from: the game that option requires."""
    if not context.options.get('legacy-fleet') or os.environ.get('LEGACY_GAME'):
        return {}
    needed = next(option['requires'] for option in PROFILE['options'] if option['id'] == 'legacy-fleet')
    install = context.dependency(needed)
    return {'LEGACY_GAME': str(install / 'retail/game')} if install else {}


def _bake(context):
    """Build the HD packs now, rather than in front of someone waiting to play."""
    context.stage('bake', 0.0)
    argv = ['/bin/bash', str(HERE / 'viewer.sh')]
    if context.options.get('legacy-fleet'):
        argv.append('--legacy')
    argv.append('--bake-materials')
    environment = {**os.environ, 'RETROPRISM_HOME': str(context.home), 'DW_HD_ALL': '1', 'DW_HUD_HD': '1',
                   **_legacy(context)}
    with subprocess.Popen(argv, cwd=HERE, env=environment, stdout=sys.stderr, stderr=subprocess.PIPE, text=True) as work:
        for line in work.stderr:
            sys.stderr.write(line)
            if step := re.match(r'HD pack (\d+) of (\d+)', line):
                context.stage('bake', int(step[1]) / int(step[2]))
    if work.returncode:
        raise subprocess.CalledProcessError(work.returncode, argv)
    (context.install / BAKED).touch()


def prepare(context):
    disc = _disc()
    state = status(context)
    if state['installed']:
        context.note('The game is already prepared.')
        if state['keeps_release']:
            context.stage('link', 0.0)
            disc.update(context.install, context.stage)
        if context.options.get('hd') or context.options.get('dev'):
            _bake(context)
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
    if context.options.get('hd') or context.options.get('dev'):
        try:
            _bake(context)
        except subprocess.CalledProcessError:
            # The game is already playable; only the HD packs are missing.
            context.note('The HD packs could not be built. The game is ready without them.')


def _session(context, script, flags):
    if not status(context)['installed']:
        context.fail(NOT_PREPARED, 'Prepare the game from its disc image first.')
    # A newer package brings a newer adapter: completing it takes a moment.
    disc, stamp = _disc(), context.install / 'adapter-version'
    current = disc.adapter_version()
    if current and (context.install / disc.EXECUTABLE).is_file() and (not stamp.is_file() or stamp.read_text().strip() != current):
        disc.update(context.install)
    # Missing HD packs fall back to the original textures. Whoever pressed Play
    # should not wait minutes for them behind a window that shows nothing.
    environment = {'RETROPRISM_HOME': str(context.home), 'DW_NO_BAKE': '1', **_legacy(context)}
    if context.options.get('gl33'):
        environment['DW_GL33'] = '1'
    return {'argv': ['/bin/bash', str(HERE / script), *flags], 'environment': environment, 'directory': HERE}


def play(context):
    flags = []
    if context.options.get('hd'):
        flags.append('--hd-all')
    if context.options.get('legacy-fleet'):
        flags.append('--legacy')
    # A development session answers F4 with the mission panel and keeps its own saves.
    if context.options.get('dev'):
        flags.append('--dev')
    return _session(context, 'launch.sh', flags)


def view(context):
    # The viewer reads its own saved settings and takes only --legacy, first.
    flags = ['--legacy'] if context.options.get('legacy-fleet') else []
    return _session(context, 'viewer.sh', flags)
