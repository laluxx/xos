"""Real headless shell protocol test. Progress fixtures never write a disk."""
import json
import subprocess
import time
from pathlib import Path

from .install_progress import publish
from .wayland import Desktop, artifact_dir, wait_for


def run():
    directory = artifact_dir('installer-island')
    directory.mkdir(parents=True)
    with Desktop(directory) as desktop:
        monitors = desktop.boot()
        progress = Path(desktop.env['XOS_INSTALL_PROGRESS'])
        log = directory/'quickshell.log'
        for state, phase, completed in [('installing', 'realize-system', 4),
                                         ('failed', 'realize-system', 4),
                                         ('complete', 'ready-to-reboot', 8)]:
            publish(progress, state, phase, completed, 8)
            wait_for(lambda: f'XOS_INSTALL_UI {state} {phase}' in log.read_text(errors='replace'),
                     'rendered installation island: '+state, timeout=15)
            time.sleep(.6)
            subprocess.run(['grim', '-o', monitors[0]['name'], str(directory/(state+'.png'))],
                           env=desktop.env, check=True, capture_output=True, timeout=10)
        # Ignore the offer. Its state and the live shell must remain alive.
        time.sleep(3)
        if not desktop.ipc('monitors'):
            raise ValueError('Live desktop did not survive the ignored reboot offer')
        publish(progress, 'installing', 'mount', 3, 8)
        wait_for(lambda: 'XOS_INSTALL_UI installing mount' in log.read_text(errors='replace'),
                 'live UI remains interactive', timeout=15)
    (directory/'result.json').write_text(json.dumps({'status': 'passed',
        'scope': 'real UI with progress fixtures; no disk installation',
        'checks': ['installing', 'failure', 'completion', 'ignored reboot offer', 'live desktop retained']}, indent=2)+'\n')
    print(f'PASS / installation island / screenshots and evidence: {directory}')
    return 0
