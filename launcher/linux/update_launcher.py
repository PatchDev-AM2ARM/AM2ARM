"""Package both 1.6.5 edition patches with the verified ARM64 launcher runtime."""
import argparse
import copy
import hashlib
import io
import json
from pathlib import Path
import shutil
import tempfile
from zipfile import ZIP_DEFLATED, ZipFile

from knulli_image import IMAGE, add_image
from build_launcher import adapt_display_session, standalone_display


ROOT = Path(__file__).resolve().parents[2]
BASE_SHA256 = '3f7e0ccb00f1b64955b62899421832dd1c5980a937143b65f98eca8a178a695a'
APP = 'am2arm-launcher/AM2ARM/'
INVENTORY = 'am2arm-launcher/dependencies/inventory.tsv'


def sha256(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def display_session():
    return adapt_display_session((ROOT / 'native/unified/runtime/nextui_session.py').read_bytes())


def display_profiles():
    return standalone_display((ROOT / 'native/unified/runtime/compat_display.py').read_bytes())


def update(base, patch_root, output, inventory):
    if base.resolve() == output.resolve() or sha256(base) != BASE_SHA256:
        raise ValueError('Select the 1.6.3 Beta 1 ARM64 launcher and a separate output ZIP.')
    editions = ROOT / 'launcher/linux/launcher/edition-releases.json'
    sources = {
        'AM2ARM-READ-ME.txt': ROOT / 'launcher/linux/launcher/AM2ARM-READ-ME.txt',
        APP + 'runtime/installation.py': ROOT / 'native/unified/runtime/first_run.py',
        APP + 'runtime/start.sh': ROOT / 'native/unified/runtime/start.sh',
        APP + 'runtime/first_run.py': ROOT / 'launcher/linux/launcher/first_run.py',
        APP + 'runtime/route.py': ROOT / 'launcher/linux/launcher/route.py',
        APP + 'runtime/first_run_gui.py': ROOT / 'launcher/linux/launcher/first_run_gui.py',
        APP + 'runtime/session.sh': ROOT / 'launcher/linux/launcher/session.sh',
        APP + 'runtime/trimui_device.py': ROOT / 'launcher/linux/launcher/trimui_device.py',
        APP + 'runtime/nextui_present.py': ROOT / 'native/unified/runtime/nextui_present.py',
    }
    manifests = {}
    for edition, version in json.loads(editions.read_text())['editions'].items():
        patch = patch_root / edition
        manifest = json.loads((patch / 'assembly.json').read_text())
        if manifest['version'] != version:
            raise ValueError('Unexpected patch version for ' + edition)
        manifests[edition] = manifest
        for name in ('assembly.json', 'game_data.xdelta', 'wrapper.bin'):
            sources[f'{APP}patcher/patch-bundle/{edition}/{name}'] = patch / name
    extra = APP + 'runtime/edition-releases.json'
    output.parent.mkdir(parents=True, exist_ok=True)
    with ZipFile(base) as old, tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        draft = Path(tmp) / output.name
        rows = old.read(INVENTORY).decode().splitlines()
        updated = inventory.read_text().splitlines()
        for edition, path in (('standard', 'data/runner'), ('dual', 'data/runner'),
                              ('standard', 'runtime/graphics/libGL.so.1'), ('dual', 'runtime/graphics/libGL.so.1')):
            key = f'{edition}\t{path}\t'
            index, = (i for i, row in enumerate(rows) if row.startswith(key))
            row, = (row for row in updated if row.startswith(key))
            fields = row.split('\t')
            file = manifests[edition]['installed_files'][path]
            if fields[4:6] != [str(file['size']), file['sha256']]:
                raise ValueError('Inventory differs from the patch for ' + path)
            rows[index] = row
        texts = {INVENTORY: ('\n'.join(rows) + '\n').encode(),
                 APP + 'runtime/nextui_session.py': display_session(),
                 APP + 'runtime/compat_display.py': display_profiles()}
        for member, before, after in (
            ('am2arm-launcher/dependencies/README.md', b'# AM2ARM 1.6.3 Linux runtime',
             b'# AM2ARM Linux runtime'),
            (APP + 'patcher/handheld_gui.py', b'AUTOPATCHER  1.6.3', b'AUTOPATCHER  1.6.5'),
        ):
            content = old.read(member)
            if content.count(before) != 1:
                raise ValueError('Unexpected base launcher contents in ' + member)
            texts[member] = content.replace(before, after)
        with ZipFile(draft, 'w', compression=ZIP_DEFLATED, compresslevel=6) as new:
            for info in old.infolist():
                name = info.filename
                if name == IMAGE:
                    continue
                if name in sources:
                    reader = sources[name].open('rb')
                elif name in texts:
                    reader = io.BytesIO(texts[name])
                else:
                    reader = old.open(info)
                with reader, new.open(copy.copy(info), 'w') as writer:
                    shutil.copyfileobj(reader, writer, 1024 * 1024)
            descriptor = copy.copy(old.getinfo(APP + 'runtime/first_run.py'))
            descriptor.filename = extra
            descriptor.external_attr = 0o100644 << 16
            new.writestr(descriptor, editions.read_bytes())
        add_image(draft)
        with ZipFile(draft) as new:
            expected = set(old.namelist()) | {extra}
            if new.testzip() or len(new.infolist()) != len(expected) or set(new.namelist()) != expected:
                raise ValueError('Rebuilt launcher failed ZIP verification.')
            for name, path in {**sources, extra: editions}.items():
                with new.open(name) as stream:
                    if hashlib.file_digest(stream, 'sha256').hexdigest() != sha256(path):
                        raise ValueError('Incorrect launcher member ' + name)
        draft.replace(output)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('previous_launcher', type=Path)
    parser.add_argument('patch_bundle_directory', type=Path, help='Folder containing standard/ and dual/')
    parser.add_argument('output', type=Path)
    parser.add_argument('--inventory', type=Path,
                        default=ROOT / 'native/unified/menus/dependencies/inventory.tsv')
    args = parser.parse_args()
    update(args.previous_launcher, args.patch_bundle_directory, args.output, args.inventory)
