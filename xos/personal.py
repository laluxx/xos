"""Capture the requested current desktop without replacing editable imports."""
import hashlib
import json
import os
from pathlib import Path
import shutil

from .config import ROOT
from .inventory import allowed_file, SKIP_DIRS

GROUPS = ('hypr', 'quickshell', 'kitty', 'emacs', 'fish', 'btop', 'cava', 'fuzzel',
          'mpv', 'yazi', 'gtk-3.0', 'gtk-4.0', 'qt6ct', 'fontconfig', 'dolphinrc',
          'mimeapps.list', 'starship.toml', 'fastfetch', 'user-dirs.dirs', 'user-dirs.locale', 'pokeget')
PREFERENCES = ('settings.json', 'state.json', 'dynamic-colors.json', 'keys.tsv',
               'kitty-font.conf', 'kitty-ground.conf', 'kitty-palette.conf')


def source_file(relative):
    if relative.parts[:2] == ('.config', 'pokeget'):
        return relative.parts == ('.config', 'pokeget', 'banlist')
    if any(part in SKIP_DIRS - {'elpa'} for part in relative.parts):
        return False
    if relative.parts in {('.config','user-dirs.dirs'),('.config','user-dirs.locale')}:
        return True
    if relative.name in {'MotionTokens.js', 'VisualTokens.js'}:
        return True
    # Installed editor packages are pinned source inputs, not an ELPA cache.
    # Recompile against the image's Emacs; never carry host .elc/.eln/.so files.
    if relative.parts[:3] == ('.config', 'emacs', 'elpa'):
        return (relative.suffix in {'.el', '.info', '.texi', '.svg', '.png', '.txt', '.md'}
                or relative.suffix == '' or relative.name in {'COPYING', 'LICENSE'}) and 'archives' not in relative.parts
    return allowed_file(relative)


def capture(root=ROOT, home=None, system=Path('/')):
    home = Path.home() if home is None else Path(home)
    target = root/'personal'
    if target.exists() or (root/'personal.json').exists():
        raise ValueError('Personal snapshot already exists; preserve user edits and refresh deliberately')
    target.mkdir()
    records = []
    def copy(source, relative):
        with source.open('rb') as stream:
            if stream.read(4) == b'\x7fELF': return
        destination = target/relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source, destination)
        destination.chmod(0o755 if source.stat().st_mode & 0o111 else 0o644)
        records.append({'path': destination.relative_to(root).as_posix(), 'source': str(source),
                        'sha256': hashlib.sha256(destination.read_bytes()).hexdigest()})
    for group in GROUPS:
        directory = home/'.config'/group
        paths = [directory] if directory.is_file() else sorted(directory.rglob('*'))
        for path in paths:
            relative = path.relative_to(home)
            if (path.is_symlink() or not path.is_file() or not source_file(relative)
                    or path.stat().st_size > 16*1024**2):
                continue
            copy(path, Path('home')/relative)
    for name in ('.bashrc','.bash_profile','.inputrc','.local/bin/pokeget-ban-last'):
        path=home/name
        if path.is_file() and not path.is_symlink(): copy(path,Path('home')/name)
    state = home/'.local/state/quickshell'
    for name in PREFERENCES:
        path=state/name
        if path.is_file() and not path.is_symlink():
            copy(path, Path('home/.local/state/quickshell')/name)
    settings = json.loads((state/'settings.json').read_text())
    current = json.loads((state/'state.json').read_text())
    wallpaper = Path(current['currentWallpaper']).expanduser()
    if not wallpaper.is_file() or wallpaper.stat().st_size > 32*1024**2:
        raise ValueError('Current wallpaper is missing or oversized')
    copy(wallpaper, Path('home/.local/share/wallpapers')/wallpaper.name)
    for name in ('icons', 'fonts'):
        directory=home/'.local/share'/name
        if directory.is_dir():
            for path in sorted(directory.rglob('*')):
                if path.is_file() and not path.is_symlink() and path.stat().st_size < 16*1024**2:
                    copy(path, Path('home/.local/share')/name/path.relative_to(directory))
    if system is not None:
        directory=system/'usr/share/sddm/themes/impasto'
        if not directory.is_dir():
            raise ValueError('The current SDDM theme is missing')
        for path in sorted(directory.rglob('*')):
            if path.is_file() and not path.is_symlink():
                copy(path, Path('sddm')/path.relative_to(directory))
    record = {'schema': 1, 'source_home': str(home), 'username': home.name,
              'display_manager': 'sddm', 'theme': 'impasto', 'shell': 'quickshell/shell.qml',
              'preferences': settings, 'wallpaper': {'source': str(wallpaper),
                  'path': 'personal/home/.local/share/wallpapers/'+wallpaper.name,
                  'sha256': hashlib.sha256(wallpaper.read_bytes()).hexdigest()},
              'files': records,
              'excluded': ['credentials', 'histories', 'clipboard', 'notifications', 'notes/tasks',
                           'biometric enrollment', 'compiled host binaries', 'caches'],
              'upstream': {'url': 'https://github.com/andreumassanet/impasto',
                           'revision': '311b808afaef4f5eb729fbbd4df8ed7e1db77bdb'}}
    (root/'personal.json').write_text(json.dumps(record, indent=2)+'\n')
    print(f'XOS / captured {len(records)} current desktop source/preference files; imports preserved')
    return record


def seed(source, home):
    """Run as the session user: first-boot defaults never replace later edits."""
    source = source/'home'
    home.mkdir(parents=True, exist_ok=True)
    for path in sorted(source.rglob('*')):
        relative = path.relative_to(source)
        if path.is_symlink():
            raise ValueError('Snapshot contains an unexpected symlink')
        target=home/relative
        if any(parent.is_symlink() for parent in target.parents if parent.is_relative_to(home)):
            raise ValueError('Refusing to seed through a user symlink')
        if path.is_dir():
            target.mkdir(parents=True, exist_ok=True)
        elif not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as stream:
                stream.write(path.read_bytes())
            target.chmod(0o755 if path.stat().st_mode & 0o111 else 0o644)
    return 0


def verify(root=ROOT):
    record=json.loads((root/'personal.json').read_text())
    errors=[]
    for item in record['files']:
        relative=Path(item['path'])
        if relative.is_absolute() or '..' in relative.parts or relative.parts[0] != 'personal':
            errors.append('Invalid personal source path')
            continue
        path=root/relative
        if item.get('status') == 'deleted':
            if path.exists(): errors.append('Unexpected restored personal source: '+str(relative))
            continue
        if path.is_symlink() or not path.is_file() or hashlib.sha256(path.read_bytes()).hexdigest() != item['sha256']:
            errors.append('Changed personal source: '+relative.as_posix())
    return errors


def prepare(source, home, playground=False):
    """One-time platform adapters; captured source and later edits survive."""
    marker=home/'.config/xos/personal-seeded-v1'
    if marker.exists():
        return
    seed(source, home)
    helper=home/'.local/bin/pokeget-ban-last'
    if helper.is_file():
        helper.write_text(helper.read_text().replace('#!/bin/bash', '#!/usr/bin/env bash', 1))
    kitty=home/'.config/kitty/kitty.conf'
    kitty.write_text(kitty.read_text().replace('/usr/bin/bash', 'bash'))
    init=home/'.config/emacs/init.el'
    init.write_text(init.read_text().replace('agda-mode locate', 'agda --emacs-mode locate')
                    .replace('(unless (server-running-p)', '(unless (or (daemonp) (server-running-p))'))
    grammars=os.environ.get('XOS_EMACS_GRAMMARS')
    if grammars:
        with (home/'.config/emacs/early-init.el').open('a') as stream:
            stream.write("\n(require 'treesit)\n(add-to-list 'treesit-extra-load-path "+json.dumps(grammars)+")\n")
    # Preserve the physical output declaration and accept a laptop/test output.
    monitors=home/'.config/hypr/modules/monitors.lua'
    monitors.write_text('hl.monitor({output = "", mode = "preferred", position = "auto", scale = 1})\n'+monitors.read_text())
    plugins=os.environ.get('XOS_HYPR_PLUGINS','').split(':')
    configuration=home/'.config/hypr/hyprland.lua'
    configuration.write_text(''.join('hl.plugin.load('+json.dumps(path)+')\n' for path in plugins if path)+configuration.read_text())
    programs=home/'.config/hypr/modules/programs.lua'
    programs.write_text(programs.read_text().replace('gtk-launch defaultbrowser','gtk-launch firefox.desktop'))
    account=home/'.config/quickshell/scripts/account.py'
    account.write_text(account.read_text().replace('/usr/lib/impasto/avatar','/run/current-system/sw/bin/xos-avatar')
                       .replace('/usr/share/polkit-1/actions/org.impasto.avatar.policy',
                                '/run/current-system/sw/share/polkit-1/actions/org.xos.avatar.policy'))
    activation='' if playground else 'dbus-update-activation-environment --systemd WAYLAND_DISPLAY DISPLAY XDG_CURRENT_DESKTOP HYPRLAND_INSTANCE_SIGNATURE'
    startup='''hl.on("hyprland.start", function()
  hl.exec_cmd("@activation@")
  -- The graphical-session target owns quickshell, wallpaper and Emacs.
end)
'''.replace('@activation@',activation or 'true')
    (home/'.config/hypr/modules/autostart.lua').write_text(startup)
    state=home/'.local/state/quickshell/state.json'
    current=json.loads(state.read_text())
    current['currentWallpaper']=str(home/'.local/share/wallpapers'/Path(current['currentWallpaper']).name)
    state.write_text(json.dumps(current,indent=2)+'\n')
    shell=home/'.config/quickshell'
    for name,relative in [('XosInstallService.qml','services/XosInstallService.qml'),
                          ('InstallPanel.qml','bar/island/InstallPanel.qml'),
                          ('InstallGlance.qml','bar/island/InstallGlance.qml')]:
        shutil.copyfile(ROOT/'desktop/personal'/name,shell/relative)
    directory=shell/'qmldir'
    with directory.open('a') as stream:
        stream.write('\nsingleton XosInstallService 1.0 services/XosInstallService.qml\n')
    island=shell/'bar/widgets/DynamicIsland.qml'
    text=island.read_text()
    text=text.replace('readonly property var panelSizes: ({','readonly property var panelSizes: ({\n        install: { width: 660, height: 500 },')
    text=text.replace('readonly property var panelComponents: ({','readonly property var panelComponents: ({\n        install: installPanel,')
    text=text.replace('width: ModuleService.restWidth, height: Theme.capsuleHeight',
                      'width: XosInstallService.active ? 190 : ModuleService.restWidth, height: Theme.capsuleHeight')
    text=text.replace('IslandRest {}','''Item {
            IslandRest { anchors.fill: parent; visible: !XosInstallService.active }
            InstallGlance { anchors.fill: parent; visible: XosInstallService.active; onRequested: root.open("install") }
        }''')
    offset=text.rfind('}')
    text=text[:offset]+'''
    Component { id: installPanel; InstallPanel { onClosed: root.close() } }
    Connections {
        target: XosInstallService
        function onAttention(): void { if (root.active) root.open("install") }
    }
    Timer { interval: 800; running: true; onTriggered: { if (root.active && XosInstallService.active) root.open("install") } }
'''+text[offset:]
    island.write_text(text)
    marker.parent.mkdir(parents=True,exist_ok=True)
    marker.write_text('1\n')


if __name__ == '__main__':
    prepare(ROOT/'personal', Path.home(), playground=os.environ.get('XOS_PLAYGROUND') == '1')
