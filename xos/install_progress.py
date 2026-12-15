"""Small atomic progress protocol shared by the root guest and unprivileged shell."""
import json
import os
import re
import sys
import tempfile
from pathlib import Path


def validate(data):
    if (not isinstance(data, dict) or type(data.get('schema')) is not int or data['schema'] != 1
            or data.get('state') not in ('installing', 'failed', 'complete')
            or type(data.get('completed')) is not int or type(data.get('total')) is not int
            or not 0 <= data['completed'] <= data['total'] or data['total'] < 1
            or not isinstance(data.get('phase'), str) or not re.fullmatch(r'[a-z][a-z-]{0,63}', data['phase'])
            or data.get('reboot') != 'offer'
            or (data['state'] == 'complete' and data['completed'] != data['total'])):
        raise ValueError('Invalid installation progress')
    return data


def publish(path, state, phase, completed, total):
    row = validate({'schema': 1, 'state': state, 'phase': phase, 'completed': completed,
                    'total': total, 'reboot': 'offer'})
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(mode='w', dir=path.parent, suffix='.tmp', delete=False) as stream:
        temporary = Path(stream.name)
        try:
            json.dump(row, stream); stream.write('\n'); stream.flush(); os.fsync(stream.fileno())
            os.fchmod(stream.fileno(), 0o644)
            os.replace(temporary, path)
        finally:
            temporary.unlink(missing_ok=True)


if __name__ == '__main__':
    if len(sys.argv) != 7:
        raise SystemExit('Expected path state phase completed total, and protocol version 1')
    if sys.argv[6] != '1':
        raise SystemExit('Unsupported progress protocol')
    publish(Path(sys.argv[1]), sys.argv[2], sys.argv[3], int(sys.argv[4]), int(sys.argv[5]))
