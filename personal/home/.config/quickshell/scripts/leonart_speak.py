#!/usr/bin/env python3
"""Local Leonart speech output."""
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import wave

PIPER_MODEL = Path.home() / '.local/share/quickshell/voice-models/voice.onnx'


def emit(kind, **values):
    print(json.dumps({'kind': kind, **values}, ensure_ascii=False), flush=True)


def speak():
    try:
        request = json.loads(sys.stdin.readline() or '{}')
        text = str(request.get('text', '')).strip()[:2400]
        text = re.sub(r'\[([^]]+)\]\([^)]+\)', r'\1', text)
        text = re.sub(r'https?://\S+', 'a link', text)
        text = re.sub(r'(?m)^\s{0,3}#{1,6}\s*', '', text)
        text = re.sub(r'[*_`~>|]+', '', text).strip()
        text = re.sub(r'\n{3,}', '\n\n', text)
        if not text:
            return 0
        if not PIPER_MODEL.is_file():
            raise RuntimeError(f'Leonart voice model is missing: {PIPER_MODEL}')
        from piper import PiperVoice
        voice = PiperVoice.load(str(PIPER_MODEL))
        with tempfile.NamedTemporaryFile(prefix='leonart-voice-', suffix='.wav', delete=False) as handle:
            path = Path(handle.name)
        try:
            with wave.open(str(path), 'wb') as wav:
                voice.synthesize_wav(text, wav)
            player = shutil.which('pw-play') or shutil.which('paplay')
            if not player:
                raise RuntimeError('Install PipeWire tools (pw-play) or PulseAudio tools (paplay) for voice replies.')
            result = subprocess.run(
                [player, '--media-category', 'Playback', '--media-role', 'Communication', str(path)],
                capture_output=True, timeout=180, check=False)
            if result.returncode:
                raise RuntimeError(result.stderr.decode(errors='replace')[-350:] or 'Audio playback failed.')
            emit('done')
            return 0
        finally:
            path.unlink(missing_ok=True)
    except Exception as error:
        emit('error', message=f'Leonart could not speak: {str(error)[:350]}')
        return 1


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == 'speak':
        sys.exit(speak())
    sys.exit('usage: leonart_speak.py speak')
