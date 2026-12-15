"""Layout-independent signatures for safety gates (Cycle 41).

Source contracts must check typed constructor identity and result type without
freezing presentation padding. This is deliberately not a Monad parser.
"""
import re


def constructor_present(source: str, name: str, type_prefix: str = "") -> bool:
    expression = (r"(?m)^  " + re.escape(name) + r"[ \t]+:[ \t]*"
                  + re.escape(type_prefix))
    return bool(re.search(expression, source))


def replace_constructor_name(source: str, name: str, replacement: str) -> str:
    """Mutation helper that preserves the source's existing colon alignment."""
    pattern = re.compile(r"(?m)^([ ]{2})" + re.escape(name) + r"(?=[ \t]+:)")
    result, count = pattern.subn(lambda m: m.group(1) + replacement, source, count=1)
    if count != 1:
        raise AssertionError("constructor declaration absent: " + name)
    return result
