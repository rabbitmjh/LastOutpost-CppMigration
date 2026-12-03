import json
import time
import traceback

import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
saved = ue.Paths.project_saved_dir()
touch_path = "/Game/Inputs/Touch/UI_TouchSimple.UI_TouchSimple_C"
touch_class = ue.load_class(None, touch_path)
controller_class = ue.load_class(None, "/Game/Framework/PC_MyController.PC_MyController_C")
ue.get_default_object(controller_class).set_editor_property("Force Touch Controls", True)
names = ("SwitchCamera", "Crouching", "SelectSecondWeapon", "SelectGrenade", "ShootBullet",
         "SelectThirdWeapon", "ReloadingWeapon", "Popup", "AirStrike")
actions = {name: ue.load_asset(f"/Game/Inputs/Actions/IA_{name}") for name in names}
grenade_class = ue.load_class(None, "/Game/Blueprints/weapons/Grenade/BP_Grenade.BP_Grenade_C")

output = open(saved + "phase18_pie.jsonl", "w", encoding="utf8")
step = 0
mark = None
deadline = time.monotonic() + 70
height = None
stock = None
clip = None
saw_grenade = False
reversal_height = None


def record(case, **values):
    output.write(json.dumps({"case": case, **values}) + "\n")
    output.flush()


def finish():
    output.close()
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def inject(controller, name):
    subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(controller, ue.EnhancedInputLocalPlayerSubsystem))
    subsystem.inject_input_vector_for_action(actions[name], ue.Vector(1, 0, 0), [], [])


def advance():
    global step, mark
    step += 1
    mark = None


def tick(_):
    global mark, height, stock, clip, saw_grenade, reversal_height
    try:
        assert time.monotonic() < deadline, f"Timeout at step {step}"
        world = editor.get_game_world()
        player = game.get_player_pawn(world, 0) if world else None
        if not player or game.get_time_seconds(world) < 2:
            return
        props = player.get_editor_property
        player.set_editor_property("can_be_damaged", False)
        controller = game.get_player_controller(world, 0)
        now = game.get_time_seconds(world)
        active = props("ActiveWeapon")
        spring = props("SpringArm")
        current_height = spring.get_editor_property("relative_location").z
        selected = props("IsSelectingWeapon")
        saw_grenade = saw_grenade or bool(game.get_all_actors_of_class(world, grenade_class))
        if mark is None:
            mark = now
            if step in (1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13):
                inject(controller, {1: "SwitchCamera", 2: "Crouching", 3: "Crouching", 4: "SelectSecondWeapon",
                                    5: "SelectGrenade", 7: "ShootBullet", 8: "SelectThirdWeapon",
                                    9: "ShootBullet", 10: "ReloadingWeapon", 11: "AirStrike",
                                    12: "Crouching", 13: "Crouching"}[step])

        elapsed = now - mark
        if step == 0:
            assert not props("isDead") and props("curentHealth") == props("maxHealth")
            assert active == props("Rifle") and props("CameraActive") == props("TPS_camera")
            assert props("M_RadialBlur") and props("WBPPopup")
            widgets = ue.WidgetLibrary.get_all_widgets_of_class(world, touch_class, True)
            assert len(widgets) == 1 and isinstance(widgets[0], ue.OutpostTouchControls)
            height = current_height
            stock = props("GrenadeCount")
            record("initialization_and_forced_touch", hp=props("curentHealth"), touch_widgets=len(widgets), height=height)
        elif step == 1 and elapsed >= 0.25:
            assert props("CameraActive") == props("FPS_Camera")
            record("switch_camera")
        elif step == 2 and elapsed >= 1:
            assert props("isCrouching") and abs(current_height - height) > 1, current_height
            record("crouch", height=current_height)
        elif step == 3 and elapsed >= 1:
            assert not props("isCrouching") and abs(current_height - height) < 2, current_height
            record("stand", height=current_height)
        elif step == 4 and elapsed >= 1.5:
            assert active == props("Pistol") and not selected
            record("pistol_selection")
        elif step == 5 and elapsed >= 1.5:
            assert not active and not selected and props("bGrenadeAiming"), (active, selected, props("bGrenadeAiming"))
            assert player.mesh.get_anim_instance().get_class() == props("UnarmedAnimationClass"), (player.mesh.get_anim_instance().get_class().get_path_name(), props("UnarmedAnimationClass").get_path_name())
            record("unarmed_grenade_selection")
        elif step == 6:
            assert props("GrenadeCount") == stock
        elif step == 7 and elapsed >= 2 and not props("bThrowingGrenade"):
            assert props("GrenadeCount") == stock - 1 and saw_grenade, (props("GrenadeCount"), saw_grenade)
            record("one_grenade", count=props("GrenadeCount"))
        elif step == 8 and elapsed >= 4:
            assert active == props("Shotgun") and not selected and not props("bGrenadeAiming"), (active, selected, props("bGrenadeAiming"), props("bThrowingGrenade"))
            assert player.mesh.get_anim_instance().get_class() == props("ArmedAnimationClass"), player.mesh.get_anim_instance().get_class().get_path_name()
            clip = active.get_editor_property("CurrentClip")
            record("rearm_and_cancel_grenade")
        elif step == 9 and elapsed >= 1:
            assert active.get_editor_property("CurrentClip") == clip - 1 and not props("isShooting")
            record("single_shot_and_release", before=clip, after=clip - 1)
        elif step == 10 and elapsed >= 5:
            assert active.get_editor_property("CurrentClip") == clip and not props("isReloading")
            record("reload", magazine=clip)
        elif step == 11 and elapsed >= 0.5:
            assert props("IsAirStrikeTargeting")
            record("air_strike_input")
        elif step == 12 and elapsed >= 0.12:
            assert props("isCrouching") and 11 < current_height < height - 1, current_height
            reversal_height = current_height
        elif step == 13 and not props("isCrouching"):
            assert current_height >= reversal_height - 3, (reversal_height, current_height)
            if elapsed < 0.4:
                return
            assert abs(current_height - height) < 2, current_height
            record("crouch_reversal", from_height=reversal_height, to_height=current_height)
        elif step == 14:
            record("done")
            finish()
            return
        else:
            return
        advance()
    except Exception:
        record("error", step=step, message=traceback.format_exc())
        finish()


handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
