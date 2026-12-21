#!/usr/bin/env python3
"""Offline contract checks for the OneClient backend and mapping gate."""

from __future__ import annotations

import argparse
import json
import subprocess
import sys
import zipfile
from pathlib import Path

from generate_oneclient_calamus_mappings import CRITICAL, class_members, generate


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--jar", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--source-root", type=Path, required=True)
    args = parser.parse_args()

    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    current, missing = generate(args.jar)
    header = (args.source_root / "include" / "slinky" / "runtime_backend.hpp").read_text(encoding="utf-8")
    source = (args.source_root / "src" / "engine" / "runtime" / "runtime_backend.cpp").read_text(encoding="utf-8")
    init = (args.source_root / "src" / "engine" / "protected" / "init.cpp").read_text(encoding="utf-8")
    calamus = (args.source_root / "src" / "engine" / "runtime" / "oneclient_calamus_backend.cpp").read_text(encoding="utf-8")
    hook_installer = (args.source_root / "src" / "engine" / "jni" / "hook_installer.cpp").read_text(encoding="utf-8")
    with zipfile.ZipFile(args.jar) as archive:
        _, _, entity_methods = class_members(archive.read("net/minecraft/unmapped/C_74425583.class"))
        _, _, base_entity_methods = class_members(archive.read("net/minecraft/unmapped/C_42232651.class"))
    checks = [
        ("mapping manifest hash", manifest.get("jar_sha256") == current["jar_sha256"]),
        ("required mapping count", len(CRITICAL) == current["required_mappings"]),
        ("required mappings present", missing == 0),
        ("lifecycle state machine", all(state in source for state in
                                         ("DISABLED", "STARTING", "WAITING_FOR_JVM", "READY", "RELOADING", "STOPPING", "STOPPED", "FAILED"))),
        ("typed lookup descriptors", "struct MethodSpec" in header and "struct FieldSpec" in header),
        ("static Calamus key methods", "is_static" in header and "GetStaticMethodID" in calamus and
         '"m_57566831"' in calamus and '"m_48437315"' in calamus),
        ("startup resolves the dedicated backend", "g_oneclient_backend->resolve" in init and
         "g_oneclient_backend->install_hooks" in init),
        ("existing hook path remains singular", "single bytecode ingress" in init and
         "if (hooks_installed_) return true" in calamus),
        ("paired callback shutdown", "tick_callback_depth_" in calamus and "render_callback_depth_" in calamus),
        ("Calamus movement bridge target", ("m_52468627", "(FF)V") in entity_methods and
         ("m_66390769", "(FFF)V") in base_entity_methods and
         "kCalamusMoveHeading" in hook_installer and "kCalamusMoveFlying" in hook_installer),
    ]
    failed = [name for name, passed in checks if not passed]
    for name, passed in checks:
        print(f"{'PASS' if passed else 'FAIL'}: {name}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
