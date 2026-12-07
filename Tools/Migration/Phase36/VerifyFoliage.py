import json
import os
import time
import traceback

import unreal as ue

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
saved = ue.Paths.project_saved_dir()
foliage_class = ue.load_class(None, "/Script/Foliage.InstancedFoliageActor")
landscape_class = ue.load_class(None, "/Script/Landscape.LandscapeProxy")
heightfield_class = ue.load_class(None, "/Script/Landscape.LandscapeHeightfieldCollisionComponent")
suspect_names = {"LandscapeHeightfieldCollisionComponent_387", "LandscapeHeightfieldCollisionComponent_403"}
deadline = time.monotonic() + 85
result = None
capture_started = None
screenshot = os.path.join(saved, "Phase36_GameMap.png")


def trace(component, position, distance):
    offset = ue.Vector(0, 0, distance)
    hit = component.line_trace_component(position + offset, position - offset, False, False, False)
    if isinstance(hit, tuple) and isinstance(hit[0], bool):
        return hit[0]
    return hit is not None and hit is not False


def inspect(world):
    foliage = []
    for actor in game.get_all_actors_of_class(world, foliage_class):
        for component in actor.get_components_by_class(ue.InstancedStaticMeshComponent):
            count = component.get_instance_count()
            if not count:
                continue
            collision = component.get_collision_enabled()
            indices = sorted({0, count // 2, count - 1})
            positions = [component.get_instance_transform(i, True).translation for i in indices]
            foliage.append({
                "mesh": component.get_editor_property("static_mesh").get_path_name(),
                "instances": count,
                "samples": len(positions),
                "nonzero_locations": sum(p.length() > 0 for p in positions),
                "collision": str(collision),
                "trace_hits": (sum(trace(component, p, 1200) for p in positions)
                               if collision != ue.CollisionEnabled.NO_COLLISION else 0),
            })
    landscape = {}
    for actor in game.get_all_actors_of_class(world, landscape_class):
        for component in actor.get_components_by_class(heightfield_class):
            name = component.get_name()
            if name in suspect_names:
                position, _, _ = ue.SystemLibrary.get_component_bounds(component)
                landscape[name] = trace(component, position, 20000)
    return {"foliage": foliage, "landscape": landscape}


def finish(**details):
    with open(os.path.join(saved, "phase36_foliage.json"), "w", encoding="utf8") as output:
        json.dump(details, output, indent=2)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global result, capture_started
    try:
        now = time.monotonic()
        assert now < deadline, "GameMap PIE timed out"
        world = editor.get_game_world()
        if not world or game.get_time_seconds(world) < 3:
            return
        if result is None:
            result = inspect(world)
            ue.SystemLibrary.execute_console_command(world, 'HighResShot 1 filename="' + screenshot.replace("\\", "/") + '"')
            capture_started = now
        elif os.path.isfile(screenshot) or now - capture_started > 12:
            finish(**result, screenshot=os.path.isfile(screenshot))
    except Exception:
        finish(error=traceback.format_exc())


ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
