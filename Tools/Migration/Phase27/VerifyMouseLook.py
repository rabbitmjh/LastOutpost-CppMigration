import json
import time
import traceback

import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
mouse_context = ue.load_asset("/Game/Inputs/IMC_MouseLook")
look = ue.load_asset("/Game/Inputs/Actions/IA_MouseLook")
camera_action = ue.load_asset("/Game/Inputs/Actions/IA_SwitchCamera")
deadline = time.monotonic() + 50
state = 0
mark = 0
samples = []


def finish(**result):
    with open(ue.Paths.project_saved_dir() + "phase27_mouse.json", "w", encoding="utf8") as output:
        json.dump(result, output)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def difference(a, b):
    return (a - b + 180) % 360 - 180


def tick(_):
    global state, mark, start, key_names, mouse_key_active, context_active
    try:
        assert time.monotonic() < deadline, f"Timed out at step {state}"
        world = editor.get_game_world()
        pawn = ue.GameplayStatics.get_player_pawn(world, 0) if world else None
        if not pawn:
            return
        now = ue.GameplayStatics.get_time_seconds(world)
        if now < 2 or now - mark < 0.3:
            return
        pawn.set_editor_property("can_be_damaged", False)
        controller = ue.GameplayStatics.get_player_controller(world, 0)
        subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(controller, ue.EnhancedInputLocalPlayerSubsystem))
        if state == 0:
            keys = subsystem.query_keys_mapped_to_action(look)
            key_names = [str(ue.InputLibrary.key_get_display_name(key, False)) for key in keys]
            mouse_key_active = any(ue.InputLibrary.key_is_mouse_button(key) for key in keys)
            context_active = subsystem.has_mapping_context(mouse_context) is not None
        if state in (0, 2):
            camera = pawn.get_editor_property("CameraActive")
            expected = pawn.get_editor_property("TPS_camera" if state == 0 else "FPS_Camera")
            assert camera == expected, "Unexpected active camera"
            start = camera.get_world_rotation()
            subsystem.inject_input_vector_for_action(look, ue.Vector(16, 12, 0), [], [])
        else:
            rotation = pawn.get_editor_property("CameraActive").get_world_rotation()
            yaw = difference(rotation.yaw, start.yaw)
            pitch = difference(rotation.pitch, start.pitch)
            samples.append({"camera": "TPS" if state == 1 else "FPS", "yaw": yaw, "pitch": pitch})
            if state == 3:
                finish(mouse_context=context_active, mouse_key=mouse_key_active, mapped_keys=key_names, samples=samples)
                return
            subsystem.inject_input_vector_for_action(camera_action, ue.Vector(1, 0, 0), [], [])
        state += 1
        mark = now
    except Exception:
        finish(error=traceback.format_exc())


handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
