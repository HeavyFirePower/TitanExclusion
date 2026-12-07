"""Run in UE with -run=pythonscript -script=<absolute path to this file>."""
import json
import re
from pathlib import Path
import unreal as ue

ROOT = "/TEProceduralAnimation"
registry = ue.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
registry.wait_for_completion()
options = ue.AssetRegistryDependencyOptions(True, True, True, True, True)
assets = registry.get_assets_by_path(ROOT, recursive=True)
errors = []
entries = {}
required = {"DA_ProcAnim_" + kind + "_01" for kind in ("AssaultRifle","SMG","SniperRifle")}
required.update(("L_ProcAnim_Showcase_01","SM_ProcAnim_ReferenceBody_01","SM_ProcAnim_SightRing_01",
                 "SM_ProcAnim_AlignmentBoard_01","SM_ProcAnim_OpticRiser_01","M_ProcAnim_VertexFinish_01"))
for asset in assets:
    name = str(asset.asset_name)
    package = str(asset.package_name)
    cls = str(asset.asset_class_path.asset_name)
    if not re.fullmatch(r"(DA|SM|M|L)_ProcAnim_[A-Z][A-Za-z0-9]*_[0-9]{2}", name):
        errors.append(name + " naming")
    if "Blueprint" in cls or cls == "ObjectRedirector":
        errors.append(name + " " + cls)
    deps = sorted(str(d) for d in registry.get_dependencies(asset.package_name,options) or [])
    errors.extend(name + " -> " + d for d in deps if not d.startswith((ROOT+"/","/Engine/","/Script/")))
    entries[name] = {"class":cls,"package":package,"dependencies":deps}
if missing := required-entries.keys():
    errors.append("missing assets " + str(missing))
# Traverse incoming package edges to detect indirect paths into old content, including soft references.
legacy = {str(a.package_name) for a in registry.get_assets_by_path("/Game/Legacy",True)}
pending = list(legacy)
while pending:
    for ref in registry.get_referencers(pending.pop(), options) or []:
        parent = str(ref)
        if parent not in legacy:
            legacy.add(parent)
            pending.append(parent)
errors.extend("transitive Legacy " + e["package"] for e in entries.values() if e["package"] in legacy)
path = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))/"Reports/TEProceduralAnimation/PackageAudit.json"
path.parent.mkdir(parents=True,exist_ok=True)
path.write_text(json.dumps({"scope":ROOT,"assets":entries,"errors":errors},indent=2),encoding="utf8")
if errors:
    raise RuntimeError(str(errors))
ue.log("TEANIM_PACKAGE_OK " + str(len(entries)))
