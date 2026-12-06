"""D1-8 graybox arena builder.

Idempotent: removes actors whose label starts with "Arena_" and rebuilds them.
Keep this script in sync with the arena layout documented in 开发计划.md E.15.
"""
import math
import unreal

ARENA_PREFIX = "Arena_"
WALL_HALF = 2500.0
WALL_THICKNESS = 50.0
WALL_HEIGHT = 400.0
MOB_RADIUS = 1500.0
MOB_COUNT = 10

LEVEL_PATH = "/Game/Game/Map/MainMap"
CUBE_PATH = "/Engine/BasicShapes/Cube.Cube"
MATERIAL_PATH = "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"


def log(message):
    print("=== BUILD ARENA: {} ===".format(message))


def main():
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)

    cube = unreal.load_asset(CUBE_PATH)
    material = unreal.load_asset(MATERIAL_PATH)
    if not cube:
        log("ERROR: failed to load {}".format(CUBE_PATH))
        return

    # 幂等清理：只删除本脚本创建的 Arena_* actor
    removed = 0
    for actor in actor_subsystem.get_all_level_actors():
        if actor.get_actor_label().startswith(ARENA_PREFIX):
            actor_subsystem.destroy_actor(actor)
            removed += 1
    log("removed {} old arena actors".format(removed))

    def spawn_box(label, location, scale):
        actor = actor_subsystem.spawn_actor_from_class(
            unreal.StaticMeshActor, unreal.Vector(*location), unreal.Rotator(0.0, 0.0, 0.0))
        actor.set_actor_label(label)
        actor.set_actor_scale3d(unreal.Vector(*scale))
        component = actor.static_mesh_component
        component.set_editor_property("static_mesh", cube)
        if material:
            component.set_material(0, material)
        component.set_collision_profile_name("BlockAll")
        return actor

    def spawn_target(label, location, tag):
        actor = actor_subsystem.spawn_actor_from_class(
            unreal.TargetPoint, unreal.Vector(*location), unreal.Rotator(0.0, 0.0, 0.0))
        actor.set_actor_label(label)
        actor.set_editor_property("tags", [unreal.Name(tag)])
        return actor

    wall_scale_x = (WALL_HALF * 2.0) / 100.0
    wall_scale_t = WALL_THICKNESS / 100.0
    wall_scale_h = WALL_HEIGHT / 100.0
    wall_offset = WALL_HALF + WALL_THICKNESS * 0.5
    wall_z = WALL_HEIGHT * 0.5

    spawn_box("Arena_Wall_North", (0.0, wall_offset, wall_z), (wall_scale_x, wall_scale_t, wall_scale_h))
    spawn_box("Arena_Wall_South", (0.0, -wall_offset, wall_z), (wall_scale_x, wall_scale_t, wall_scale_h))
    spawn_box("Arena_Wall_East", (wall_offset, 0.0, wall_z), (wall_scale_t, wall_scale_x, wall_scale_h))
    spawn_box("Arena_Wall_West", (-wall_offset, 0.0, wall_z), (wall_scale_t, wall_scale_x, wall_scale_h))

    obstacle_scale = (2.0, 2.0, 3.5)
    obstacle_z = 350.0 * 0.5
    for suffix, (x, y) in {
        "NE": (800.0, 800.0),
        "NW": (-800.0, 800.0),
        "SE": (800.0, -800.0),
        "SW": (-800.0, -800.0),
    }.items():
        spawn_box("Arena_Obstacle_{}".format(suffix), (x, y, obstacle_z), obstacle_scale)

    spawn_target("Arena_Center", (0.0, 0.0, 100.0), "ArenaCenter")
    spawn_target("Arena_BossSpawn", (1500.0, 0.0, 100.0), "ArenaBossSpawn")

    for index in range(MOB_COUNT):
        angle = math.radians(18.0 + 36.0 * index)
        x = math.cos(angle) * MOB_RADIUS
        y = math.sin(angle) * MOB_RADIUS
        spawn_target("Arena_MobSpawn_{:02d}".format(index + 1), (x, y, 100.0), "ArenaMobSpawn")

    # 墙体/障碍在运行时动态重建导航；同时抬高导航边界覆盖墙体
    for actor in actor_subsystem.get_all_level_actors():
        class_name = actor.get_class().get_name()
        if class_name == "RecastNavMesh":
            try:
                actor.set_editor_property(
                    "runtime_generation", unreal.RuntimeGenerationType.DYNAMIC)
                log("RecastNavMesh runtime_generation=DYNAMIC")
            except Exception as exc:
                log("WARNING: failed to set runtime generation: {}".format(exc))
        if class_name == "NavMeshBoundsVolume":
            actor.set_actor_scale3d(unreal.Vector(40.0, 40.0, 4.0))
            log("NavMeshBoundsVolume scale set to (40,40,4)")

    saved = level_subsystem.save_current_level()
    log("save_current_level -> {}".format(saved))
    log("done: 4 walls, 4 obstacles, 1 center, 1 boss, {} mob spawn points".format(MOB_COUNT))


main()
