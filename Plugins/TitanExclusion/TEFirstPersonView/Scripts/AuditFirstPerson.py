"""Run with UnrealEditor-Cmd Project.uproject -run=pythonscript -script=<this file>."""
import json
import re
from pathlib import Path
import unreal as ue

ROOT = "/TEFirstPersonView"
FUNCTION = ROOT + "/Functions/MF_FirstPerson_Projection_01"
KINDS = ("Weapon", "Skin", "Cloth")
APPROVED = {ROOT + "/Materials/M_Master_Substrate" + kind + "1P_01": kind for kind in KINDS}
DEPENDENCY_ROOTS = (ROOT+"/", "/Engine/", "/Script/", "/TEShaderLibrary/")
REGISTRY = ue.AssetRegistryHelpers.get_asset_registry()
EDIT = ue.MaterialEditingLibrary
OPTIONS = ue.AssetRegistryDependencyOptions(True, True, True, True, True)

def package(obj):
    return obj.get_path_name().split(".")[0]

def material_root(instance):
    current = instance
    seen = set()
    while isinstance(current, ue.MaterialInstance):
        path = current.get_path_name()
        if path in seen:
            return None
        seen.add(path)
        current = current.get_editor_property("parent")
    return current

def panel(material):
    return sorted((str(n.get_editor_property("parameter_name")), str(n.get_editor_property("group")), int(n.get_editor_property("sort_priority")))
                  for n in ue.ObjectIterator(ue.MaterialExpression) if n.get_outer() == material
                  and isinstance(n, (ue.MaterialExpressionParameter, ue.MaterialExpressionTextureSampleParameter)))

def run():
    REGISTRY.search_all_assets(True)
    REGISTRY.wait_for_completion()
    errors = []
    checks = {}
    fn = ue.load_asset(FUNCTION)
    for path, kind in APPROVED.items():
        master = ue.load_asset(path)
        original = ue.load_asset("/TEShaderLibrary/PBR/Masters/M_Master_Substrate_" + kind)
        preset = ue.load_asset(ROOT + "/Materials/MI_" + kind + "1P_Standard_01")
        if not all((master, original, preset, fn)):
            errors.append(path + " missing required asset")
            continue
        front = EDIT.get_material_property_input_node(master, ue.MaterialProperty.MP_FRONT_MATERIAL)
        wpo = EDIT.get_material_property_input_node(master, ue.MaterialProperty.MP_WORLD_POSITION_OFFSET)
        spec = panel(master)
        checks[path] = {
            "Rule03": material_root(preset) == master,
            "Rule12": isinstance(front, ue.MaterialExpressionQualitySwitch) and isinstance(wpo, ue.MaterialExpressionMaterialFunctionCall)
                    and wpo.get_editor_property("material_function") == fn and not master.get_editor_property("use_material_attributes"),
            "Rule13": bool(spec) and spec == panel(original) and all(0 <= priority <= 49 for _, _, priority in spec)
        }
        errors.extend(path + " " + rule for rule, valid in checks[path].items() if not valid)

    assets = REGISTRY.get_assets_by_path(ROOT, True)
    for asset in assets:
        path = str(asset.package_name)
        name = str(asset.asset_name)
        cls = str(asset.asset_class_path.asset_name)
        if not re.fullmatch(r"[A-Z]+_[A-Z][A-Za-z0-9]*_[A-Z][A-Za-z0-9]*_[0-9]{2}", name):
            errors.append(path + " invalid asset name")
        if "Blueprint" in cls or cls == "ObjectRedirector":
            errors.append(path + " prohibited asset class")
        for dep in REGISTRY.get_dependencies(asset.package_name, OPTIONS) or []:
            if not str(dep).startswith(DEPENDENCY_ROOTS):
                errors.append(path + " -> " + str(dep))

    # Reverse traversal also catches a Legacy package reached through another mount.
    visited = {str(a.package_name) for a in REGISTRY.get_assets_by_path("/Game/Legacy", True)}
    queue = list(visited)
    while queue:
        for edge in REGISTRY.get_referencers(queue.pop(), OPTIONS) or []:
            target = str(edge)
            if target not in visited:
                visited.add(target)
                queue.append(target)
    errors.extend(p + " reaches Legacy" for p in sorted(visited) if p.startswith(ROOT + "/"))

    approved_instances = []
    for entry in REGISTRY.get_assets_by_path("/Game", True):
        path = str(entry.package_name)
        if path.startswith(("/Game/Legacy/", "/Game/Maps/TestMaps/")) or str(entry.asset_class_path.asset_name) != "MaterialInstanceConstant":
            continue
        root = material_root(entry.get_asset())
        if root and package(root) in APPROVED:
            approved_instances.append(path)
    report = {"scope": ROOT, "approvedParents": checks, "contentAssets": len(assets),
              "businessInstancesWithApproved1PParent": sorted(approved_instances), "errors": errors}
    folder = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "Reports/TEFirstPersonView"
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "FirstPersonAudit.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    if errors:
        raise RuntimeError("\n".join(errors))
    ue.log("TEVIEW_AUDIT_OK " + str(len(assets)))

run()
