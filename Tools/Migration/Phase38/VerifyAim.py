import json
import math
import time
import traceback
import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
game = ue.GameplayStatics
game_defaults = ue.get_default_object(game)
system = ue.get_default_object(ue.SystemLibrary)
target_class = ue.load_class(None, "/Game/Blueprints/Monsters/Skeleton/BP_Skeleton.BP_Skeleton_C")
actions = {name: ue.load_asset("/Game/Inputs/Actions/IA_" + name)
           for name in ("SwitchCamera", "Aiming", "SelectFirstWeapon", "SelectSecondWeapon", "SelectThirdWeapon", "ShootBullet")}
advanced = "-OutpostPhase39" in ue.SystemLibrary.get_command_line()
deadline = time.monotonic() + 65
state = 0
mark = 0
rows = []
target = None
old_view = None
hip_rotation = None
cover = None
burst = {}


def prop(obj, name):
    return obj.get_editor_property(name)


def xyz(value):
    return [value.x, value.y, value.z]

def angle_between(a, b):
    dot = sum(x * y for x, y in zip(xyz(a), xyz(b)))
    return math.degrees(math.acos(max(-1, min(1, dot))))

def make_target(world, position, radius):
    transform = ue.Transform(location=position)
    actor = game_defaults.call_method(
        "BeginDeferredActorSpawnFromClass",
        args=(world, target_class, transform, ue.SpawnActorCollisionHandlingMethod.ALWAYS_SPAWN,
              None, ue.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT),
    )
    game_defaults.call_method("FinishSpawningActor", args=(actor, transform, ue.SpawnActorScaleMethod.MULTIPLY_WITH_ROOT))
    controller = actor.get_controller()
    if controller and prop(controller, "brain_component"):
        prop(controller, "brain_component").stop_logic("Aim target")
    prop(actor, "character_movement").disable_movement()
    prop(actor, "mesh").set_collision_enabled(ue.CollisionEnabled.NO_COLLISION)
    capsule = prop(actor, "capsule_component")
    capsule.set_capsule_size(radius, radius)
    capsule.set_collision_profile_name("BlockAll", True)
    for field in ("MaxHP", "CurrentHP"):
        system.call_method("SetDoublePropertyByName", args=(actor, field, 500.0))
    return actor


def finish(**extra):
    with open(ue.Paths.project_saved_dir() + "phase38_aim.json", "w", encoding="utf8") as output:
        json.dump({"rows": rows, **extra}, output, indent=2)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(delta_seconds):
    global state, mark, target, old_view, hip_rotation, cover, burst
    try:
        assert time.monotonic() < deadline, f"Timed out at step {state}"
        world = editor.get_game_world()
        player = game.get_player_pawn(world, 0) if world else None
        if not player:
            return
        now = game.get_time_seconds(world)
        if now < 2 or (state != 15 and now - mark < 0.4) or prop(player, "IsSelectingWeapon"):
            return
        pc = game.get_player_controller(world, 0)
        subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(pc, ue.EnhancedInputLocalPlayerSubsystem))
        def inject(name):
            subsystem.inject_input_vector_for_action(actions[name], ue.Vector(1, 0, 0), [], [])
        if state == 0:
            player.set_editor_property("can_be_damaged", False)
            prop(player, "character_movement").disable_movement()
            player.set_actor_location(ue.Vector(0, 0, 10000), False, True)
            inject("SwitchCamera")
        elif state in (1, 5, 9):
            old_view = None
            hip_rotation = prop(prop(prop(player, "ActiveWeapon"), "root_component"), "relative_rotation")
            inject("Aiming")
        elif state in (2, 6, 10):
            if not prop(player, "isAiming"):
                return
            weapon = prop(player, "ActiveWeapon")
            gun = prop(weapon, "FP_Gun")
            scope = prop(weapon, "ScopeCamera")
            view = game.get_player_camera_manager(world, 0)
            view_fwd = ue.MathLibrary.get_forward_vector(view.get_camera_rotation())
            if old_view is None:
                old_view = view_fwd
                control = pc.get_control_rotation()
                pc.set_control_rotation(ue.Rotator(0, control.pitch + 8, control.yaw + 12))
                mark = now
                return
            rotation = gun.get_socket_rotation("Muzzle")
            mesh_rotation = gun.get_world_rotation()
            muzzle = gun.get_socket_location("Muzzle")
            scope_fwd = scope.get_forward_vector()
            angle = angle_between(view_fwd, scope_fwd)
            barrel_fwd = ue.MathLibrary.get_forward_vector(rotation)
            rows.append(dict(weapon=weapon.get_class().get_name(), view=xyz(view_fwd),
                             muzzle_x=xyz(barrel_fwd), muzzle_y=xyz(ue.MathLibrary.get_right_vector(rotation)),
                             muzzle_z=xyz(ue.MathLibrary.get_up_vector(rotation)),
                             view_origin=xyz(view.get_camera_location()), muzzle=xyz(muzzle),
                             mesh_to_muzzle=xyz(muzzle-gun.get_world_location()), scope=xyz(scope_fwd),
                             scope_error_degrees=angle,
                             look_change_degrees=angle_between(old_view, view_fwd),
                             mesh_x=xyz(ue.MathLibrary.get_forward_vector(mesh_rotation)),
                             mesh_y=xyz(ue.MathLibrary.get_right_vector(mesh_rotation)),
                             mesh_z=xyz(ue.MathLibrary.get_up_vector(mesh_rotation)),
                             camera_uses_control_rotation=prop(prop(player,"FPS_Camera"), "use_pawn_control_rotation"),
                             sockets=[str(name) for name in gun.get_all_socket_names()]))
            shotgun = state == 10
            target = make_target(world, view.get_camera_location() + view_fwd * 500, 160 if shotgun else 12)
            inject("ShootBullet")
        elif state in (3, 7, 11):
            rows[-1]["target_damage"] = 500 - prop(target, "CurrentHP")
            target.destroy_actor()
            inject("Aiming")
        elif state in (4, 8, 12):
            rows[-1]["hip_uses_control_rotation"] = prop(prop(player, "FPS_Camera"), "use_pawn_control_rotation")
            restored = prop(prop(prop(player, "ActiveWeapon"), "root_component"), "relative_rotation")
            rows[-1]["hip_rotation_error"] = max(abs((a - b + 180) % 360 - 180)
                                                    for a, b in zip((restored.roll, restored.pitch, restored.yaw),
                                                                    (hip_rotation.roll, hip_rotation.pitch, hip_rotation.yaw)))
            if state == 12:
                if not advanced:
                    finish(passed=True)
                    return
                inject("SelectFirstWeapon")
            else:
                inject("SelectSecondWeapon" if state == 4 else "SelectThirdWeapon")
        elif state == 13:
            assert prop(player, "ActiveWeapon") == prop(player, "Rifle")
            prop(player, "character_movement").set_movement_mode(ue.MovementMode.MOVE_FLYING)
            inject("Aiming")
        elif state == 14:
            assert prop(player, "isAiming")
            burst = {"ammo": prop(prop(player, "ActiveWeapon"), "CurrentClip"), "max_speed": 0.0, "max_angle": 0.0}
        elif state == 15:
            weapon = prop(player, "ActiveWeapon")
            view = game.get_player_camera_manager(world, 0)
            control = pc.get_control_rotation()
            pc.set_control_rotation(ue.Rotator(0, control.pitch, control.yaw + 80 * delta_seconds))
            player.add_movement_input(ue.MathLibrary.get_right_vector(view.get_camera_rotation()), 1.0)
            facing = ue.MathLibrary.get_forward_vector(view.get_camera_rotation())
            burst["max_speed"] = max(burst["max_speed"], player.get_velocity().length())
            burst["max_angle"] = max(burst["max_angle"], angle_between(facing, prop(weapon, "ScopeCamera").get_forward_vector()))
            inject("ShootBullet")
            if now - mark < 0.85:
                return
            burst["rounds"] = burst["ammo"] - prop(weapon, "CurrentClip")
            prop(player, "character_movement").disable_movement()
        elif state == 16:
            weapon = prop(player, "ActiveWeapon")
            view = game.get_player_camera_manager(world, 0)
            origin = view.get_camera_location()
            forward = ue.MathLibrary.get_forward_vector(view.get_camera_rotation())
            muzzle = prop(weapon, "FP_Gun").get_socket_location("Muzzle")
            lip = origin + (muzzle - origin) * 0.75
            projected = sum(a * b for a, b in zip(xyz(lip-origin), xyz(forward)))
            offset = (lip - origin - forward * projected).length()
            assert offset > 1, "Test cover must be offset from the crosshair ray"
            target = make_target(world, origin + forward * 500, 35)
            cover = make_target(world, lip, min(5, offset * 0.4))
            inject("ShootBullet")
        elif state == 17:
            finish(passed=True, burst=burst, cover_damage=500-prop(cover,"CurrentHP"),
                   behind_cover_damage=500-prop(target,"CurrentHP"))
            return
        else:
            finish(passed=True)
            return
        mark = now
        state += 1
    except Exception:
        finish(error=traceback.format_exc())


handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
