import json
import time
import traceback
import unreal as ue

editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
actions = {key: ue.load_asset("/Game/Inputs/Actions/IA_" + key)
           for key in ("SelectGrenade", "ShootBullet")}
grenade_class = ue.load_class(None, "/Game/Blueprints/weapons/Grenade/BP_Grenade.BP_Grenade_C")
saved = ue.Paths.project_saved_dir()
check_trajectory = "-OutpostPhase39" in ue.SystemLibrary.get_command_line()
deadline = time.monotonic() + 50
stage = "equip"
mark = 0
samples = []
info = {}


def xyz(value):
    return [value.x, value.y, value.z]

def bounced(hit, _velocity):
    if "first_impact" not in info:
        # Unreal exposes BreakHitResult on the Python struct, with ImpactPoint as output six.
        info["first_impact"] = xyz(hit.to_tuple()[5])
        info["impact_time"] = game.get_time_seconds(editor.get_game_world()) - mark


def finish(**result):
    with open(saved + "phase33_grenade.json", "w", encoding="utf8") as output:
        json.dump({**info, **result}, output, indent=2)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global stage, mark, grenade, trajectory
    try:
        assert time.monotonic() < deadline, f"Timed out at {stage}"
        world = editor.get_game_world()
        player = game.get_player_pawn(world, 0) if world else None
        if not player:
            return
        now = game.get_time_seconds(world)
        if now < 2:
            return
        pc = game.get_player_controller(world, 0)
        subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(pc, ue.EnhancedInputLocalPlayerSubsystem))
        props = player.get_editor_property
        if stage == "equip":
            player.set_editor_property("can_be_damaged", False)
            info["stock_before"] = props("GrenadeCount")
            props("character_movement").disable_movement()
            player.set_actor_location(player.get_actor_location() + ue.Vector(0, 0, 350), False, True)
            pc.set_control_rotation(ue.Rotator(0, 0, pc.get_control_rotation().yaw))
            subsystem.inject_input_vector_for_action(actions["SelectGrenade"], ue.Vector(1, 0, 0), [], [])
            stage = "aim"
            mark = now
        elif stage == "aim" and props("bGrenadeAiming") and now - mark > 1.2:
            if check_trajectory:
                trajectory = player.get_component_by_class(ue.load_class(None, "/Script/Engine.LineBatchComponent"))
                assert trajectory and trajectory.get_editor_property("visible"), "Trajectory not visible during aim"
                info["trajectory_visible_during_aim"] = True
            info["preview_velocity"] = xyz(props("PredictedGrenadeVelocity"))
            info["preview_impact"] = props("HasGrenadeImpact")
            decal = props("GrenadePreviewDecalRef")
            if info["preview_impact"] and decal:
                info["preview_location"] = xyz(decal.get_world_location())
            subsystem.inject_input_vector_for_action(actions["ShootBullet"], ue.Vector(1, 0, 0), [], [])
            stage = "release"
        elif stage == "release":
            if not props("bThrowingGrenade"):
                return
            if check_trajectory:
                assert not trajectory.get_editor_property("visible"), "Trajectory survived release"
                info["trajectory_cleared_on_release"] = True
            aim = pc.get_control_rotation()
            pc.set_control_rotation(ue.Rotator(0, -45, aim.yaw + 25))
            mark = now
            stage = "flight"
        elif stage == "flight":
            actors = game.get_all_actors_of_class(world, grenade_class)
            if not actors:
                return
            grenade = actors[0]
            movement = grenade.get_component_by_class(ue.ProjectileMovementComponent)
            info["gravity_scale"] = movement.get_editor_property("projectile_gravity_scale")
            info["speed_limit"] = movement.get_editor_property("max_speed")
            info["initial_speed"] = movement.get_editor_property("initial_speed")
            root = grenade.get_editor_property("root_component")
            info["root_class"] = root.get_class().get_name()
            info["root_physics"] = root.is_simulating_physics()
            info["root_radius"] = root.get_editor_property("sphere_radius") if isinstance(root, ue.SphereComponent) else None
            info["stock_after"] = props("GrenadeCount")
            mark = now
            movement.get_editor_property("on_projectile_bounce").add_callable(bounced)
            stage = "sample"
        if stage == "sample":
            actors = game.get_all_actors_of_class(world, grenade_class)
            if not actors:
                finish(flight_seconds=now-mark, samples=samples)
                return
            movement = grenade.get_component_by_class(ue.ProjectileMovementComponent)
            if not samples or now - mark - samples[-1]["t"] >= 0.07:
                samples.append({"t": now-mark, "location": xyz(grenade.get_actor_location()), "velocity": xyz(movement.velocity)})
    except Exception:
        finish(error=traceback.format_exc(), stage=stage)


ue.EditorPythonScripting.set_keep_python_script_alive(True)
handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
