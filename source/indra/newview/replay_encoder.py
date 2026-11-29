#!/usr/bin/env python3
"""Bundle a pinned, standalone Replay encoder when the distributor builds Aelo.

No Python package is installed. Residents use the packaged executable offline.
Wheels and executables have independent SHA-256 pins from imageio-ffmpeg 0.8.1.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from urllib.request import urlopen
import zipfile

VERSION = 'imageio-ffmpeg-0.8.1'
PROVENANCE = 'https://github.com/imageio/imageio-ffmpeg/blob/v0.8.1/tools/ffmpeg-sources.json'
MAX_BYTES = 256 * 1024 * 1024
PINS = {
    'windows-x86_64': (
        '82/0c/a1d49f3dd2688bd750b4986f8e271ad11f8e729a896070ea25f587b44da8/imageio_ffmpeg-0.8.1-py3-none-win_amd64.whl',
        'f27ca4cb85e2d4946deedbce1a81245dfd942a2bcf94b53676fb3956aa95bf1b',
        'ffmpeg-win-x86_64-v9.0.2.exe', '3256173f3f8bffd7df12227c68adf68025edb1832273a9530688a7bb1ed8edec',
        'https://github.com/GyanD/codexffmpeg/releases/tag/9.0.2'),
    'windows-aarch64': (
        'ee/39/ab95a2afd202772a69aab1fa5015f13b038f289c8617242cc5eebd0ec0e1/imageio_ffmpeg-0.8.1-py3-none-win_arm64.whl',
        '0b7079e63dc34f97e43db5a5b7b9efb85edc1c6623313e0a4a17ebc7c2ce7a51',
        'ffmpeg-win-aarch64-v9.0.1.exe', 'a169b9d26b2380be66211022525c9ac16affc923ba05b561024e57c5ed4281f9',
        'https://github.com/BtbN/FFmpeg-Builds/releases/tag/autobuild-2026-08-31-13-27'),
    'macos-x86_64': (
        'da/24/2c3a7c69453bfb8374ddbbb5007346bad4a4247bc86882f3521cd615f929/imageio_ffmpeg-0.8.1-py3-none-macosx_10_13_x86_64.whl',
        '9538a10e598257263b5de1a1c1b86e7603417bc219245b1e279b452e5e48cc20',
        'ffmpeg-macos-x86_64-v9.0.2', 'a45b462cf91ed89148ae218c4577e30896485d7a6792c3673bcf5f823fa01b63',
        'https://evermeet.cx/ffmpeg/'),
    'macos-aarch64': (
        '2b/47/9f9b654f853598bae0850fa22bba168103e45d31b5a2a893ed474f28d54a/imageio_ffmpeg-0.8.1-py3-none-macosx_12_0_arm64.whl',
        '5636d691e36e5274b13fe38182b1f627b2e35dcecc63944012c2470f9484fc45',
        'ffmpeg-macos-aarch64-v9.0', '591260c945d0eef150e3bf82b0ef988bd36a9cecc18ff05d6679617159f0a95e',
        'https://www.osxexperts.net/'),
    'linux-x86_64': (
        'de/0f/49292fbef69ee10ebcf97bb741602521caafcc6966d5fa1a2b868cc15655/imageio_ffmpeg-0.8.1-py3-none-manylinux_2_28_x86_64.whl',
        '050d6850601c3b3890bd2b28306f3b842b3daea390a561101174375a1c460bda',
        'ffmpeg-linux-x86_64-v9.0.2', '0d709a0bed1a43f24cd2c420878c63afea4580671b6949ad19ed124572f3bc3d',
        'https://github.com/BtbN/FFmpeg-Builds/releases/tag/autobuild-2026-09-30-13-08'),
    'linux-aarch64': (
        '53/02/e139e53a71f33f728cb2ce6c1124edc29e4c008427923f01a4d37f9a1867/imageio_ffmpeg-0.8.1-py3-none-manylinux_2_28_aarch64.whl',
        'fad3176f859b25869e60a8ed79957d4e3ed74a97a95e5f0cdcb91455f6c6d00e',
        'ffmpeg-linux-aarch64-v9.0.2', '0b0b5ac30495b4e07ce1321b8d58200f901f57782884a8b6b264c7528c2c9e77',
        'https://github.com/BtbN/FFmpeg-Builds/releases/tag/autobuild-2026-09-30-13-08'),
}


def sha(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def fetch(platform, cache):
    archive, expected, member, binary_sha, _ = PINS[platform]
    cache.mkdir(parents=True, exist_ok=True)
    target = cache / (platform + '.whl')
    if not target.is_file() or sha(target) != expected:
        print('Downloading the pinned Replay exporter for ' + platform, flush=True)
        with tempfile.NamedTemporaryFile(dir=cache, delete=False) as stream:
            temporary = Path(stream.name)
            try:
                with urlopen('https://files.pythonhosted.org/packages/' + archive, timeout=30) as response:
                    total = 0
                    while block := response.read(1024 * 1024):
                        total += len(block)
                        if total > MAX_BYTES:
                            raise RuntimeError('Replay encoder download exceeds its size limit')
                        stream.write(block)
                stream.close()
                if sha(temporary) != expected:
                    raise RuntimeError('Replay encoder download failed its checksum check')
                os.replace(temporary, target)
            finally:
                temporary.unlink(missing_ok=True)
    with zipfile.ZipFile(target) as wheel:
        item = wheel.getinfo('imageio_ffmpeg/binaries/' + member)
        if item.file_size > MAX_BYTES:
            raise RuntimeError('Replay encoder is too large')
        binary = wheel.read(item)
        if hashlib.sha256(binary).hexdigest() != binary_sha:
            raise RuntimeError('Replay executable failed its checksum check')
        license = wheel.read('imageio_ffmpeg-0.8.1.dist-info/licenses/LICENSE')
    return binary, license


def bundle(destination, cache, platform):
    destination, cache = Path(destination), Path(cache)
    platforms = ['macos-x86_64', 'macos-aarch64'] if platform == 'macos-universal' else [platform]
    name = 'ffmpeg.exe' if platform.startswith('windows-') else 'ffmpeg'
    binary, stamp = destination / name, destination / 'encoder.json'
    license = Path(__file__).with_name('replay-licenses') / 'GPL-3.0.txt'
    if hashlib.sha256(license.read_bytes().replace(b'\r\n', b'\n')).hexdigest() != '8ceb4b9ee5adedde47b31e975c1d90c73ad27b6b165a1dcd80c7c545eb65b903':
        raise RuntimeError('Replay encoder license payload failed validation')
    identity = {p: PINS[p][3] for p in platforms}
    if stamp.is_file() and binary.is_file():
        try:
            prior = json.loads(stamp.read_text(encoding='utf-8'))
            if (prior['platform'] == platform and prior['inputs'] == identity and prior['sha256'] == sha(binary)
                    and (destination / 'GPL-3.0.txt').is_file()
                    and (destination / 'THIRD_PARTY_NOTICES.txt').is_file()
                    and (destination / 'imageio-LICENSE.txt').is_file()):
                return binary
        except (KeyError, ValueError):
            pass
    destination.mkdir(parents=True, exist_ok=True)
    # Extract only the named member; wheel paths never become filesystem paths.
    with tempfile.TemporaryDirectory(prefix='aelo-encoder-', dir=destination.parent) as temporary:
        pending = Path(temporary) / name
        for part in platforms:
            data, wrapper_license = fetch(part, cache)
            target = Path(temporary) / part
            target.write_bytes(data)
            target.chmod(0o755)
            if platform != 'macos-universal':
                shutil.copy2(target, pending)
        if platform == 'macos-universal':
            subprocess.run(['lipo', '-create', *(str(Path(temporary) / p) for p in platforms), '-output', str(pending)], check=True)
            subprocess.run(['lipo', str(pending), '-verify_arch', 'x86_64', 'arm64'], check=True)
            subprocess.run(['codesign', '--force', '--sign', '-', str(pending)], check=True)
            pending.chmod(0o755)
        os.replace(pending, binary)
        shutil.copyfile(license, destination / 'GPL-3.0.txt')
        (destination / 'imageio-LICENSE.txt').write_bytes(wrapper_license)
        notes = ['FFmpeg — Replay MP4/GIF exporter', 'FFmpeg is a separate external program.',
                 'FFmpeg source: https://ffmpeg.org/download.html#get-sources',
                 'Build provenance and pinned original executable hashes: ' + PROVENANCE,
                 'FFmpeg build/source information by distributor:']
        notes.extend(p + ': ' + PINS[p][4] for p in platforms)
        notes.extend(['Imageio-ffmpeg wheel distribution: ' + VERSION,
                      'https://github.com/imageio/imageio-ffmpeg/tree/v0.8.1',
                      'GPL-3.0.txt applies to FFmpeg. imageio-LICENSE.txt covers the wheel wrapper.'])
        (destination / 'THIRD_PARTY_NOTICES.txt').write_text('\n'.join(notes) + '\n', encoding='utf-8')
        result = dict(platform=platform, inputs=identity, sha256=sha(binary), distribution=VERSION)
        (Path(temporary) / 'encoder.json').write_text(json.dumps(result, indent=2) + '\n', encoding='utf-8')
        os.replace(Path(temporary) / 'encoder.json', stamp)
    return binary


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--destination', type=Path, required=True)
    parser.add_argument('--cache', type=Path, required=True)
    parser.add_argument('--platform', choices=[*PINS, 'macos-universal'], required=True)
    args = parser.parse_args()
    try:
        print('Replay exporter ready: ' + str(bundle(args.destination, args.cache, args.platform)), flush=True)
    except (OSError, RuntimeError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        parser.exit(1, 'Could not prepare the bundled Replay exporter: ' + str(exc) + '\nRetry this build after checking your connection.\n')
