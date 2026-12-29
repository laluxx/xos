"""Small shared configuration, with no mutable host configuration inputs."""
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
COLORS = {"background", "surface", "foreground", "muted", "accent",
          "secondary", "warning", "error"}
SUPPORTED_SERVICES = frozenset({
    'network', 'audio', 'personal', 'printing', 'bluetooth',
    'desktop-integration', 'containers', 'virtualization', 'remote-access',
})


def validate_services(services):
    """Check backend capabilities; Monad owns service values and composition."""
    if not isinstance(services, list) or any(not isinstance(service, str) or not service for service in services):
        raise ValueError('invalid services: expected a list of service names')
    if len(services) != len(set(services)):
        raise ValueError('duplicate services')
    unsupported = sorted(set(services) - SUPPORTED_SERVICES)
    if unsupported:
        raise ValueError('unsupported services: ' + ', '.join(repr(service) for service in unsupported))
    return services


def validate_machine(machine):
    if not isinstance(machine, dict) or set(machine) != {'hostname', 'timezone', 'locale'}:
        raise ValueError('machine needs exactly hostname, timezone and locale')
    patterns = {'hostname': r'[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?',
                'timezone': r'[A-Za-z0-9_+-]+(?:/[A-Za-z0-9_+-]+)*',
                'locale': r'[a-z]{2,3}_[A-Z]{2}\.UTF-8'}
    for field, pattern in patterns.items():
        value = machine[field]
        if not isinstance(value, str) or not re.fullmatch(pattern, value) or len(value) > 255:
            raise ValueError(f'invalid machine.{field}')
    return machine


def validate_manifest(data):
    if not isinstance(data, dict) or type(data.get('schema')) is not int or data['schema'] != 2:
        raise ValueError("unsupported manifest schema")
    if not isinstance(data.get("name"), str) or not re.fullmatch(r"[A-Z][A-Z0-9]{1,15}", data["name"]):
        raise ValueError("invalid manifest name")
    if not isinstance(data.get("version"), str) or not re.fullmatch(r"\d+\.\d+\.\d+", data["version"]):
        raise ValueError("version must be major.minor.patch")
    if data.get("system") != "x86_64-linux":
        raise ValueError("supported system is x86_64-linux")
    packages = data.get("packages")
    if not isinstance(packages, list) or not packages:
        raise ValueError("manifest needs packages")
    seen = set()
    for package in packages:
        if not isinstance(package, dict):
            raise ValueError("invalid package record")
        attr = package.get("nix", "")
        if not isinstance(attr, str) or not re.fullmatch(r"[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)*", attr):
            raise ValueError(f"invalid Nix attribute: {attr!r}")
        if attr in seen:
            raise ValueError(f"duplicate package: {attr}")
        if not isinstance(package.get("role"), str) or not package["role"]:
            raise ValueError(f"package needs role: {attr}")
        seen.add(attr)
    theme = data.get("theme", {})
    if not isinstance(theme, dict) or set(theme) != COLORS:
        raise ValueError("manifest needs the complete theme")
    for color in theme.values():
        if not isinstance(color, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", color):
            raise ValueError("theme colors must be #RRGGBB")
    validate_machine(data.get('machine'))
    return data


def load_manifest(root=ROOT):
    try:
        return validate_manifest(json.loads((root / "xos.json").read_text()))
    except (OSError, json.JSONDecodeError) as error:
        raise ValueError(f"cannot read manifest: {error}") from error


def render(text, values):
    values = {**values, **{key + "_hex": value.lstrip("#") for key, value in values.items()}}
    def replace(match):
        key = match.group(1)
        if key not in values:
            raise ValueError(f"missing template value: {key}")
        return values[key]
    return re.sub(r"@([a-z][a-z0-9_]*)@", replace, text)
