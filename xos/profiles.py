"""Read and validate Monad's profile output; inheritance stays in Monad."""
import json
import re

from .config import ROOT, validate_manifest


def validate_profiles(result):
    """Validate emitted structure without resolving inheritance or choosing packages."""
    if not isinstance(result, dict) or result.get("schema") != 1:
        raise ValueError("unsupported profile catalogue")
    profiles = result.get("profiles")
    if not isinstance(profiles, list) or not profiles:
        raise ValueError("profile catalogue needs profiles")
    seen = set()
    for profile in profiles:
        if not isinstance(profile, dict):
            raise ValueError("invalid profile record")
        identifier = profile.get("id")
        if not isinstance(identifier, str) or not re.fullmatch(r"[a-z][a-z0-9-]{0,31}", identifier) or identifier in seen:
            raise ValueError(f"invalid or duplicate profile: {identifier}")
        seen.add(identifier)
        try:
            manifest = validate_manifest(profile.get("manifest"))
        except ValueError as error:
            raise ValueError(f"profile {identifier}: {error}") from error
        if manifest.get("profile") != identifier or type(manifest.get("desktop")) is not bool:
            raise ValueError(f"invalid manifest identity or desktop flag: {identifier}")
        services = manifest.get("services")
        if not isinstance(services, list) or any(not isinstance(service, str) or not service for service in services):
            raise ValueError(f"invalid services: {identifier}")
        if len(services) != len(set(services)):
            raise ValueError(f"duplicate services: {identifier}")
    if not isinstance(result.get("default"), str) or result["default"] not in seen:
        raise ValueError("default profile is not declared")
    return result


def load_profiles(root=ROOT):
    try:
        return validate_profiles(json.loads((root / "profiles.json").read_bytes()))
    except (OSError, ValueError, TypeError) as error:
        raise ValueError(f"profile catalogue unavailable; run make run ARGS=--configure: {error}") from error


def profile_by_id(identifier, root=ROOT):
    for profile in load_profiles(root)["profiles"]:
        if profile["id"] == identifier:
            return profile
    raise ValueError(f"unknown profile: {identifier}")
