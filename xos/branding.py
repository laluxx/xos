"""Rebrand source snapshots while keeping upstream authorship discoverable."""
import json
import re
import shutil

from .config import ROOT
from .inventory import refresh_imports, write_inventory


def rebrand_text(text):
    urls = []
    def preserve(match):
        urls.append(match.group())
        return f"\x00URL{len(urls) - 1}\x00"
    text = re.sub(r"(?:https?://)?(?:github\.com|[a-z0-9.-]+\.github\.io)/[^\s\"'<>)*]+", preserve, text)
    text = re.sub(r"\bImpasto\b", "XOS", text)
    text = text.replace("Impasto", "Xos").replace("IMPASTO", "XOS").replace("impasto", "xos")
    for index, url in enumerate(urls):
        text = text.replace(f"\x00URL{index}\x00", url)
    return text


def brand_imports(root=ROOT):
    record_path = root / "imports.json"
    record = json.loads(record_path.read_text())
    renames = {}
    paths = sorted((root / "imports").rglob("*"), key=lambda path: len(path.parts), reverse=True)
    for path in paths:
        if path.is_file():
            try:
                original = path.read_text()
            except (UnicodeError, OSError):
                continue
            branded = rebrand_text(original)
            if branded != original:
                path.write_text(branded)
        name = path.name.replace("Impasto", "Xos").replace("IMPASTO", "XOS").replace("impasto", "xos")
        if name != path.name:
            target = path.with_name(name)
            path.rename(target)
            renames[path.relative_to(root).as_posix()] = target.relative_to(root).as_posix()
    for entry in record["files"]:
        entry.setdefault("original_sha256", entry["sha256"])
        original_path = entry["path"]
        for before, after in renames.items():
            if entry["path"] == before or entry["path"].startswith(before + "/"):
                entry["path"] = after + entry["path"][len(before):]
        if entry["path"] != original_path:
            entry["original_path"] = original_path
    record_path.write_text(json.dumps(record, indent=2) + "\n")
    # All former palette-board marks become the XOS symbol without changing consumers.
    qs = root / "imports/quickshell"
    assets = qs / "assets"
    assets.mkdir(exist_ok=True)
    shutil.copyfile(root / "assets/xos-mark.svg", assets / "xos-mark.svg")
    (qs / "components/PaletteBoard.qml").write_text('''// XOS mark. Original component provenance: see THIRD_PARTY.org.
import QtQuick
import Quickshell
Item {
    id: root
    property real size: 64
    implicitWidth: size
    implicitHeight: size
    Image {
        anchors.fill: parent
        source: Qt.resolvedUrl("../assets/xos-mark.svg")
        fillMode: Image.PreserveAspectFit
        smooth: false
        SequentialAnimation on opacity {
            running: Quickshell.env("XOS_NO_ANIMATION") !== "1"
            loops: Animation.Infinite
            NumberAnimation { to: 0.65; duration: 1200 }
            NumberAnimation { to: 1; duration: 1200 }
        }
    }
}
''')
    for relative in ["settings/SystemSection.qml", "settings/SettingsPanel.qml"]:
        path = qs / relative
        text = path.read_text()
        text = text.replace('text: "github.com/andreumassanet/impasto"', 'text: "XOS / Your system. Every pixel."')
        text = text.replace('"https://github.com/andreumassanet/impasto"', '"file:///etc/xos/source/README.org"')
        text = text.replace('"https://andreumassanet.github.io/impasto-docs/"', '"file:///etc/xos/source/README.org"')
        path.write_text(text)
    alternate_logo = qs / "caelestia/assets/logo.svg"
    if alternate_logo.exists():
        shutil.copyfile(root / "assets/xos-mark.svg", alternate_logo)
    refresh_imports(root)
    write_inventory(root)
    print("XOS branding applied to imported source; upstream notices retained.")
    return 0
