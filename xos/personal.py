"""Capture the requested current desktop without replacing editable imports."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil

from .config import ROOT
from .inventory import allowed_file, SKIP_DIRS, STATE_NAMES

BUILT = ('.elc', '.eln', '.so', '.o', '.a', '.pyc', '.log', '.gz', 'gz', '.tar', '.zip', '~')
PRIVATE = re.compile(r'(?i)(secret|credential|token|password|authinfo|cookie|private\.key)')
GROUPS = ('hypr', 'quickshell', 'kitty', 'emacs', 'btop', 'cava', 'fuzzel',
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
    # Editor packages and the user's own modes are kept whole (helpers, data,
    # images), not just their Lisp. The image recompiles them with its own Emacs:
    # never carry host bytecode or binaries, download indexes, keyrings or archives.
    if relative.parts[:3] in {('.config', 'emacs', 'elpa'), ('.config', 'emacs', 'lisp')}:
        if (set(relative.parts) & {'archives', 'gnupg'} or relative.name.startswith('#')
                or relative.name.endswith(BUILT)):
            return False
        return (relative.parts[2] == 'elpa' or allowed_file(relative)
                or not relative.name.startswith('.') and not PRIVATE.search(relative.name)
                and relative.name not in STATE_NAMES)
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


def refresh(root=ROOT):
    """Recapture this desktop. Local snapshot edits are never discarded."""
    import tempfile
    errors = verify(root)
    if errors:
        raise ValueError(f'The snapshot has {len(errors)} local edits; keep or commit them first: {errors[0]}')
    with tempfile.TemporaryDirectory(prefix='.personal-', dir=root) as temporary:
        staged = Path(temporary)
        capture(staged)
        # Pinned upstream artwork, licenses and fonts are not part of the live
        # home capture. Keep them, with their original provenance.
        record = json.loads((staged/'personal.json').read_text())
        captured = {item['path'] for item in record['files']}
        for item in json.loads((root/'personal.json').read_text())['files']:
            if (item['path'] in captured or item.get('status') == 'deleted'
                    or not item['path'].startswith(('personal/upstream/', 'personal/home/.local/share/fonts/'))):
                continue
            (staged/item['path']).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(root/item['path'], staged/item['path'])
            record['files'].append(item)
        (staged/'personal.json').write_text(json.dumps(record, indent=2)+'\n')
        # Capture completed: only now replace the previous snapshot.
        (root/'personal').rename(staged/'previous')
        (staged/'personal').rename(root/'personal')
        os.replace(staged/'personal.json', root/'personal.json')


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
                          ('ProgressEdge.qml','bar/island/ProgressEdge.qml'),
                          ('ProgressBadge.qml','bar/island/ProgressBadge.qml'),
                          ('InstallPanel.qml','bar/island/InstallPanel.qml'),
                          ('InstallGlance.qml','bar/island/InstallGlance.qml')]:
        shutil.copyfile(ROOT/'desktop/personal'/name,shell/relative)
    directory=shell/'qmldir'
    with directory.open('a') as stream:
        stream.write('\nsingleton XosInstallService 1.0 services/XosInstallService.qml\n')
    island=shell/'bar/widgets/DynamicIsland.qml'
    text=island.read_text()
    text=text.replace('readonly property var panelSizes: ({','readonly property var panelSizes: ({\n        install: { width: 700, height: 470 },')
    text=text.replace('readonly property var panelComponents: ({','readonly property var panelComponents: ({\n        install: installPanel,')
    text=text.replace('width: ModuleService.restWidth, height: Theme.capsuleHeight',
                      'width: XosInstallService.active ? (XosInstallService.installing ? 340 : 200) : ModuleService.restWidth, height: Theme.capsuleHeight')
    text=text.replace('IslandRest {}','''Item {
            IslandRest { anchors.fill: parent; visible: !XosInstallService.active }
            InstallGlance { anchors.fill: parent; visible: XosInstallService.active; onRequested: root.open("install") }
        }''')
    # Resting on the island opens the log instead of the everyday summary.
    text=text.replace('SettingsService.islandSummary\n','SettingsService.islandSummary && !XosInstallService.active\n',1)
    if 'islandSummary && !XosInstallService.active' not in text or 'topLeftRadius: ' not in text:
        raise ValueError('The captured island changed its hover behavior; update the installer integration')
    if text.count('install: installPanel') != 1 or 'visible: XosInstallService.active' not in text or 'install: { width' not in text:
        raise ValueError('The captured island changed shape; update the installer integration')
    offset=text.rfind('}')
    text=text[:offset]+'''
    Component { id: installPanel; InstallPanel { onClosed: root.close() } }
    Connections {
        target: XosInstallService
        function onAttention(): void { if (root.active && !XosInstallService.welcome) root.open("install") }
    }
    Timer { interval: 800; running: true; onTriggered: { if (root.active && XosInstallService.active && !XosInstallService.welcome) root.open("install") } }
    ProgressEdge {
        anchors.fill: parent; z: 20
        visible: XosInstallService.active && (islandState.expanded ? islandState.openPanel === "install" : islandState.layer === islandState.layerModules)
        radius: root.radius; topRadius: root.topLeftRadius
        thickness: islandState.expanded ? 3 : 2.5
        progress: XosInstallService.progress
        ink: XosInstallService.toneColor(XosInstallService.state === "failed" ? "danger" : "success")
    }
    // Pointer on: the log opens. Pointer off: it folds back while nothing is asked.
    property bool installHeld: hover.hovered && XosInstallService.active
    readonly property bool installPeek: installShown && (XosInstallService.installing || XosInstallService.welcome)
    readonly property bool installShown: islandState.expanded && islandState.openPanel === "install"
    onInstallShownChanged: XosInstallService.open = installShown
    onInstallHeldChanged: if (installHeld && !islandState.expanded) installDwell.restart()
    Timer { id: installDwell; interval: 90; onTriggered: if (root.installHeld && root.active && !islandState.expanded) root.open("install") }
    Timer {
        interval: XosInstallService.installing ? 900 : 1400
        running: root.installShown && !hover.hovered && (XosInstallService.installing || XosInstallService.welcome)
        onTriggered: root.close()
    }
'''+text[offset:]
    island.write_text(text)
    # Looking at the log takes neither the keyboard nor the pointer, so the bar
    # notices when the pointer leaves.
    bar=shell/'bar/Bar.qml'; text=bar.read_text()
    for old,new in (('keyboardFocus: root.holdsKeyboard ?','keyboardFocus: root.holdsKeyboard && !island.installPeek ?'),
                    ('        active: root.holdsKeyboard\n','        active: root.holdsKeyboard && !island.installPeek\n')):
        if text.count(old) != 1: raise ValueError('The captured bar changed its focus rules; update the installer integration')
        text=text.replace(old,new)
    bar.write_text(text)
    marker.parent.mkdir(parents=True,exist_ok=True)
    marker.write_text('1\n')


if __name__ == '__main__':
    prepare(ROOT/'personal', Path.home(), playground=os.environ.get('XOS_PLAYGROUND') == '1')
