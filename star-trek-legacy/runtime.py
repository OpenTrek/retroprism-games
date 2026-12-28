"""Star Trek: Legacy as the launcher sees it. The profile stays experimental."""
import json
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
PROFILE = json.loads((HERE / 'profile.json').read_text())
NOT_PREPARED, NO_DUMP, WRONG_DUMP, MISSING_DEPENDENCY, FAILED = 4, 10, 11, 12, 14
# What the disc reader says when the image is not the release it supports.
REFUSALS = ('Unverified image', 'Unrecognized executable', 'Expected one USA retail ISO')


def _missing():
    return [name for name in PROFILE['requires']['commands'] if not shutil.which(name)]


def status(context):
    retail = context.install / 'retail'
    installed = (retail / 'source.sha256').is_file() and (retail / 'game/legacy.exe').is_file()
    return {
        'installed': installed,
        'playable': installed and (retail / 'build/legacy').is_file(),
        'keeps_release': installed,
        'needs_dump': not installed,
        'saves': len(list((retail / 'saves').glob('*'))) if installed else 0,
        'missing': _missing(),
        'update': {'available': False},
    }


def prepare(context):
    if status(context)['installed']:
        context.note('The game is already prepared.')
        return
    missing = _missing()
    if missing:
        context.fail(MISSING_DEPENDENCY, 'Missing on this system: ' + ', '.join(missing))
    if context.dump is None:
        context.fail(NO_DUMP, f"Point at the {PROFILE['edition']} disc image: {PROFILE['dump']['hint']}")
    context.stage('verify', 0.0)
    finished = subprocess.run([sys.executable, str(HERE / 'prepare.py'), '--prepare', str(context.dump)],
                              env={**_environment(context)}, stdout=subprocess.PIPE, text=True)
    for line in finished.stdout.splitlines():
        context.note(line)
    if finished.returncode:
        reason = 'the image is not the supported release' if any(word in finished.stdout for word in REFUSALS) else None
        context.fail(WRONG_DUMP if reason else FAILED, f'Preparation stopped: {reason or "see the messages above"}')
    context.stage('done', 1.0)


def _environment(context):
    import os
    return {**os.environ, 'RETROPRISM_HOME': str(context.home)}


def play(context):
    if not status(context)['installed']:
        context.fail(NOT_PREPARED, 'Prepare the game from its disc image first.')
    argv = ['/bin/bash', str(HERE / 'launch.sh')]
    if context.options.get('1080p'):
        argv.append('--1080p')
    if context.options.get('silent'):
        argv.append('--silent')
    return {'argv': argv, 'environment': {'RETROPRISM_HOME': str(context.home)}, 'directory': HERE}


def view(context):
    context.fail(NOT_PREPARED, 'This profile has no model viewer.')
