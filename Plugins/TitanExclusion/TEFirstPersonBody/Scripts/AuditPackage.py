"""Run inside UnrealEditor-Cmd using -run=pythonscript -script=<absolute path to this file>."""
import json
import re
from pathlib import Path
import unreal as ue

root = "/TEFirstPersonBody"
registry = ue.AssetRegistryHelpers.get_asset_registry()
registry.search_all_assets(True)
registry.wait_for_completion()
options = ue.AssetRegistryDependencyOptions(True, True, True, True, True)
expected = {
    "SK_FPBody_Reference_01": "SkeletalMesh",
    "SK_FPBody_Arms_01": "SkeletalMesh",
    "SKEL_FPBody_Reference_01": "Skeleton",
    "DA_FPBody_TacticalDefault_01": "TEFirstPersonBodyDataAsset",
    "DA_FPBody_HeavyArmor_01": "TEFirstPersonBodyDataAsset",
    "M_FPBody_UniformFinish_01": "Material",
    "M_FPBody_StudioFloor_01": "Material",
    "L_FirstPersonBody_Showcase_01": "World",
}
assets = {}
errors = []
for asset in registry.get_assets_by_path(root, True):
    name = str(asset.asset_name)
    package = str(asset.package_name)
    kind = str(asset.asset_class_path.asset_name)
    deps = sorted(str(d) for d in registry.get_dependencies(asset.package_name, options) or [])
    assets[name] = {"class":kind,"path":package,"dependencies":deps}
    if not re.fullmatch(r"(SK|SKEL|DA|M|L)_[A-Z][A-Za-z0-9]*_[A-Z][A-Za-z0-9]*_[0-9]{2}", name):
        errors.append("Invalid name " + name)
    if kind == "ObjectRedirector" or "Blueprint" in kind:
        errors.append(kind + " " + name)
    errors.extend(name + " -> " + d for d in deps if not d.startswith((root+"/","/Script/","/Engine/")))
for name, kind in expected.items():
    if assets.get(name, {}).get("class") != kind:
        errors.append("Missing or wrong class " + name)
legacy = {str(a.package_name) for a in registry.get_assets_by_path("/Game/Legacy",True)}
work = list(legacy)
while work:
    for ref in registry.get_referencers(work.pop(), options) or []:
        p = str(ref)
        if p not in legacy:
            legacy.add(p)
            work.append(p)
errors.extend("Recursive Legacy " + a["path"] for a in assets.values() if a["path"] in legacy)
out = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir()))/"Reports/TEFirstPersonBody"
out.mkdir(parents=True, exist_ok=True)
(out/"PackageAudit.json").write_text(json.dumps({"scope":root,"assets":assets,"errors":errors},indent=2),encoding="utf8")
if errors:
    raise RuntimeError(str(errors))
ue.log("TEBODY_PACKAGE_OK " + str(len(assets)))
