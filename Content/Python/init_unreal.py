"""Auto-runs on Unreal Editor startup when installed in <Project>/Content/Python/init_unreal.py."""
from __future__ import annotations

import os
import sys

try:
    import unreal
except ImportError:
    unreal = None


def _boot() -> None:
    if unreal is None:
        return
    is_ed = getattr(unreal, "is_editor", None)
    if callable(is_ed) and not is_ed():
        return
    # Skip commandlets unless explicitly requested (e.g. smoke tests).
    cmd_line = ""
    try:
        cmd_line = unreal.SystemLibrary.get_command_line().lower()
    except Exception:
        pass
    if "-run=" in cmd_line and os.environ.get("AGY_UE_BRIDGE_ENABLE") != "1":
        return

    here = os.path.dirname(os.path.abspath(__file__))
    if here not in sys.path:
        sys.path.insert(0, here)

    # Configured port can be overridden in env; installer patches DEFAULT_PORT if --port was passed.
    import antigravity_ue_bridge

    port = int(os.environ.get("AGY_UE_PORT", "47719"))
    try:
        antigravity_ue_bridge.start_bridge(port=port)
    except Exception as exc:
        unreal.log_warning(f"[AntigravityUE] Failed to start bridge on port {port}: {exc}")


_boot()
