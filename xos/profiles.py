"""Read and validate Monad's profile output; inheritance stays in Monad."""
import json
import re

from .config import ROOT, validate_manifest


def load_profiles(root=ROOT):
    try:
        result = json.loads((root / "profiles.json").read_text())
        if result.get("schema") != 1 or not result.get("profiles"):
            raise ValueError("unsupported profile catalogue")
        seen = set()
        for profile in result["profiles"]:
            identifier = profile["id"]
            if not re.fullmatch(r"[a-z][a-z0-9-]{0,31}", identifier) or identifier in seen:
                raise ValueError(f"invalid or duplicate profile: {identifier}")
            seen.add(identifier)
            validate_manifest(profile["manifest"])
        if result["default"] not in seen:
            raise ValueError("default profile is not declared")
        return result
    except (OSError, KeyError, json.JSONDecodeError) as error:
        raise ValueError(f"profile catalogue unavailable; run make run ARGS=--configure: {error}") from error


def profile_by_id(identifier, root=ROOT):
    for profile in load_profiles(root)["profiles"]:
        if profile["id"] == identifier:
            return profile
    raise ValueError(f"unknown profile: {identifier}")
