"""D2-1 affix data table builder.

Creates/overwrites /Game/Game/Data/DT_Affix with 6 affix types x 3 tiers.
Idempotent: every run replaces all rows. Values are initial balance data (tunable).
Keep this script in sync with 开发计划.md E.17.
"""
import json
import unreal

ASSET_DIR = "/Game/Game/Data"
ASSET_NAME = "DT_Affix"
ASSET_PATH = "{}/{}".format(ASSET_DIR, ASSET_NAME)

# 词条类型：[Tier1, Tier2, Tier3] 的 (MinValue, MaxValue)；小数表示百分比
AFFIX_TYPES = [
    ("Damage", [(0.05, 0.10), (0.10, 0.15), (0.15, 0.20)]),
    ("CooldownReduction", [(0.03, 0.05), (0.05, 0.08), (0.08, 0.10)]),
    ("CollisionSize", [(0.05, 0.10), (0.10, 0.15), (0.15, 0.20)]),
    ("SpawnActorDamage", [(0.10, 0.15), (0.15, 0.20), (0.20, 0.25)]),
    ("EffectTime", [(0.05, 0.10), (0.10, 0.15), (0.15, 0.20)]),
    ("MoveFactor", [(0.05, 0.10), (0.10, 0.15), (0.15, 0.20)]),
]

# EGlyphAffixType 的声明顺序（枚举数值）
ENUM_VALUES = {
    "Damage": 0,
    "CooldownReduction": 1,
    "CollisionSize": 2,
    "SpawnActorDamage": 3,
    "EffectTime": 4,
    "MoveFactor": 5,
}


def log(message):
    print("=== BUILD AFFIX TABLE: {} ===".format(message))


def build_rows(as_numbers):
    rows = []
    for affix_type, tiers in AFFIX_TYPES:
        for tier, (lo, hi) in enumerate(tiers, start=1):
            rows.append({
                "Name": "{}_T{}".format(affix_type, tier),
                "AffixType": ENUM_VALUES[affix_type] if as_numbers else affix_type,
                "Tier": tier,
                "MinValue": lo,
                "MaxValue": hi,
            })
    return rows


def fill(table):
    # 优先用枚举名；导入器不接受字符串时回退为枚举数值
    for as_numbers in (False, True):
        payload = json.dumps(build_rows(as_numbers))
        if unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, payload):
            log("filled rows (enum as {})".format("numbers" if as_numbers else "names"))
            return True
        log("fill failed (enum as {}), retrying".format("numbers" if as_numbers else "names"))
    return False


def main():
    table = unreal.load_asset(ASSET_PATH)
    if table:
        log("{} exists, overwriting rows".format(ASSET_PATH))
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", unreal.GlyphAffixRow.static_struct())
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        table = tools.create_asset(ASSET_NAME, ASSET_DIR, unreal.DataTable, factory)
    if not table:
        log("ERROR: failed to create {}".format(ASSET_PATH))
        return

    if not fill(table):
        log("ERROR: all fill attempts failed")
        return

    # FillDataTableFromJSONString 可能替换对象，重新加载后再读行
    table = unreal.load_asset(ASSET_PATH)
    if not table:
        log("ERROR: failed to reload {}".format(ASSET_PATH))
        return

    names = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    log("row count = {}".format(len(names)))
    for row_name in names:
        log("row {}".format(row_name))

    unreal.EditorAssetLibrary.save_asset(ASSET_PATH, only_if_is_dirty=False)
    log("saved {}".format(ASSET_PATH))


main()
