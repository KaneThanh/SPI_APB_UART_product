"""Apply clock root repair and targeted post-GRT slew fixes locally."""

import os
from pathlib import Path

from librelane.flows import Flow
from librelane.flows.classic import Classic
from librelane.steps import OpenROAD


class SplitClockRoot(OpenROAD.DetailedPlacement):
    id = "OpenROAD.SplitClockRoot"
    name = "Split Clock Root Fanout"

    def get_script_path(self):
        return str(Path(__file__).with_name("split_clock_root.tcl"))


class SelectiveUpsizing(OpenROAD.ResizerTimingPostGRT):
    id = "OpenROAD.SelectiveUpsizing"
    name = "Selective Cell Upsizing"

    def get_script_path(self):
        return str(Path(__file__).with_name("selective_upsizing.tcl"))


@Flow.factory.register("Classic")
class ClassicWithClockRootSplit(Classic):
    Substitutions = {"+OpenROAD.CTS": SplitClockRoot}
    gating_config_vars = {
        **Classic.gating_config_vars,
        SplitClockRoot.id: ["RUN_CTS"],
    }
    if os.getenv("SELECTIVE_UPSIZING", "1") == "1":
        Substitutions["+OpenROAD.ResizerTimingPostGRT"] = SelectiveUpsizing
        gating_config_vars[SelectiveUpsizing.id] = ["RUN_POST_GRT_RESIZER_TIMING"]
