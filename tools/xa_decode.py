"""Decode one local PS1 XA stream to PCM WAV using FFmpeg."""
import argparse
import json
import subprocess
import tempfile
import wave
from pathlib import Path


def decode(disc, entry, file_id, channel, coding, output):
    if coding not in (1, 4, 5):
        raise ValueError('Unsupported XA coding')
    if entry['bytes'] % 2048 or entry['lba'] < 0 or entry['bytes'] <= 0:
        raise ValueError('Invalid extent')
    output = Path(output)
    if output.exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        raw = Path(tmp) / 'stream.str'
        wav = Path(tmp) / 'stream.wav'
        count = 0
        with open(disc, 'rb') as src, raw.open('wb') as dst:
            src.seek(entry['lba'] * 2352)
            for _ in range(entry['bytes'] // 2048):
                b = src.read(2352)
                if len(b) != 2352 or b[:12] != b'\0'+b'\xff'*10+b'\0' or b[15] != 2 or b[16:20] != b[20:24]:
                    raise ValueError('Invalid XA sector')
                if b[18] & 4 and (b[16], b[17], b[19]) == (file_id, channel, coding):
                    if not b[18] & 32:
                        raise ValueError('Audio sector is not Form 2')
                    dst.write(b)
                    count += 1
        if not count:
            raise ValueError('Stream not found')
        subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-xerror', '-f', 'psxstr', '-i', str(raw), '-map', '0:a:0', '-c:a', 'pcm_s16le', str(wav)], check=True)
        with wave.open(str(wav), 'rb') as w:
            rate, channels, frames = w.getframerate(), w.getnchannels(), w.getnframes()
            if (rate, channels, w.getsampwidth(), frames) != (18900 if coding & 4 else 37800, 2 if coding & 1 else 1, 2, count * (2016 if coding & 1 else 4032)):
                raise ValueError('Unexpected decoded PCM format or length')
        wav.rename(output)
    return dict(sectors=count, rate=rate, channels=channels, frames=frames, seconds=frames/rate)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('disc', type=Path)
    p.add_argument('inventory', type=Path)
    p.add_argument('archive')
    p.add_argument('file_id', type=int)
    p.add_argument('channel', type=int)
    p.add_argument('coding', type=int)
    p.add_argument('output', type=Path)
    a = p.parse_args()
    print(json.dumps(decode(a.disc, json.loads(a.inventory.read_text())['files'][a.archive], a.file_id, a.channel, a.coding, a.output)))
