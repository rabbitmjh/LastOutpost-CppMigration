import json
import time
import traceback

import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level_editor = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
deadline = time.monotonic() + 60
state = "menu"
mark = 0
results = []


def widget_class(path):
    package = "/Game/Blueprints/UI/" + path
    return ue.load_class(None, package + "." + path.split("/")[-1] + "_C")


start = widget_class("StartMap/WBP_StartMap")
help_menu = widget_class("StartMap/WBP_StartHowTo")
win = widget_class("WinEndMap/WBP_WinEndMap")
loss = widget_class("LostEndMap/WBP_LostEndMap")
popup_action = ue.load_asset("/Game/Inputs/Actions/IA_Popup")
shot_action = ue.load_asset("/Game/Inputs/Actions/IA_ShootBullet")


def prop(obj, name):
    return obj.get_editor_property(name)


def widget(world, cls):
    matches = ue.WidgetLibrary.get_all_widgets_of_class(world, cls, True)
    assert len(matches) <= 1, "Duplicate viewport widget"
    return matches[0] if matches else None


def click(menu, name):
    assert menu
    prop(prop(menu, name), "on_clicked").broadcast()


def finish(**result):
    with open(ue.Paths.project_saved_dir() + "phase28_ui.json", "w", encoding="utf8") as output:
        json.dump({"checks": results, **result}, output)
    ue.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global state, mark
    try:
        assert time.monotonic() < deadline, f"Timed out in {state}"
        world = editor.get_game_world()
        pc = game.get_player_controller(world, 0) if world else None
        if not pc:
            return
        level = game.get_current_level_name(world)
        now = game.get_time_seconds(world)
        if level == "StartMap" and state in ("menu", "help", "close"):
            menu, help_widget = widget(world, start), widget(world, help_menu)
            if not menu or not help_widget:
                return
            assert prop(pc, "show_mouse_cursor")
            if state == "menu":
                assert help_widget.get_visibility() == ue.SlateVisibility.COLLAPSED
                click(menu, "HowToButton")
                state = "help"
            elif state == "help":
                assert help_widget.get_visibility() == ue.SlateVisibility.VISIBLE
                click(help_widget, "ReturnButton")
                state = "close"
            else:
                assert help_widget.get_visibility() == ue.SlateVisibility.COLLAPSED
                results.append("menu_help_start")
                click(menu, "StartButton")
                state = "hud"
        elif level == "GameMap" and state in ("hud", "popup_release", "hud_updated"):
            pawn = game.get_player_pawn(world, 0)
            hud = prop(pc, "WBP UI")
            if not pawn or not hud or now < 2:
                return
            popup = prop(pawn, "WBPPopup")
            ammo = str(prop(hud, "CurrentAmmoText").get_text())
            health = str(prop(hud, "CurrentHPText").get_text())
            subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(pc, ue.EnhancedInputLocalPlayerSubsystem))
            assert not prop(pc, "show_mouse_cursor")
            if state == "hud":
                assert (int(ammo), int(health)) == (50, 120), (ammo, health)
                assert popup.get_visibility() == ue.SlateVisibility.COLLAPSED
                assert any(ue.InputLibrary.key_is_keyboard_key(key) for key in subsystem.query_keys_mapped_to_action(popup_action))
                subsystem.inject_input_vector_for_action(popup_action, ue.Vector(1, 0, 0), [], [])
                state = "popup_release"
            elif state == "popup_release":
                assert popup.get_visibility() == ue.SlateVisibility.VISIBLE
                subsystem.inject_input_vector_for_action(shot_action, ue.Vector(1, 0, 0), [], [])
                game.apply_damage(pawn, 15, None, None, None)
                mark = now
                state = "hud_updated"
            elif now - mark >= 0.3:
                assert popup.get_visibility() == ue.SlateVisibility.COLLAPSED
                assert (int(ammo), int(health)) == (49, 105), (ammo, health)
                health_bar = prop(prop(hud, "WBP_HPBar"), "HPBar")
                assert abs(prop(health_bar, "percent") - 105 / 120) < 0.01
                results.extend(["keyboard_help_popup", "hud_ammo_health_and_bar"])
                instance = game.get_game_instance(world)
                for name, count in zip(("AssaultAmmo", "PistolAmmo", "ShotgunAmmo", "GrenadeCount", "AirStrikeCount"),
                                       (350, 135, 48, 3, 2)):
                    instance.set_editor_property("Result" + name, count)
                game.open_level(world, "WinEndMap")
                state = "win"
        elif level == "WinEndMap" and state == "win":
            menu = widget(world, win)
            if not menu:
                return
            assert prop(pc, "show_mouse_cursor")
            assert prop(menu, "ScoreSum") == 4293
            assert str(prop(menu, "ScoreSumText").get_text()).startswith("4293")
            results.append("win_score_4293")
            click(menu, "StartMapButton")
            state = "win_return"
        elif level == "StartMap" and state == "win_return" and widget(world, start):
            results.append("win_return")
            game.open_level(world, "LostEndMap")
            state = "loss"
        elif level == "LostEndMap" and state == "loss":
            menu = widget(world, loss)
            if not menu:
                return
            assert prop(pc, "show_mouse_cursor")
            click(menu, "StartMapButton")
            state = "loss_return"
        elif level == "StartMap" and state == "loss_return" and widget(world, start):
            results.append("loss_return")
            finish(passed=True)
    except Exception:
        finish(error=traceback.format_exc(), state=state)


handle = ue.register_slate_post_tick_callback(tick)
level_editor.editor_request_begin_play()
