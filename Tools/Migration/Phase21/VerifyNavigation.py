"""Measure actual first-wave pursuit from the production spawn positions."""
import json
import time
import traceback

import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
monster_class = ue.load_class(None, "/Game/Blueprints/Monsters/BP_MonsterBase.BP_MonsterBase_C")
samples = {}
deadline = time.monotonic() + 65
started = None


def finish(**result):
    with open(ue.Paths.project_saved_dir() + "phase21_navigation.json", "w", encoding="utf8") as report:
        json.dump(result, report, indent=2)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global started
    try:
        if time.monotonic() > deadline:
            finish(result="timeout", samples=samples)
            return
        world = editor.get_game_world()
        player = game.get_player_pawn(world, 0) if world else None
        if not player:
            return
        now = game.get_time_seconds(world)
        if started is None:
            started = now
        for monster in game.get_all_actors_of_class(world, monster_class):
            if not monster.get_actor_enable_collision():
                continue
            position = monster.get_actor_location()
            distance = (position - player.get_actor_location()).length()
            key = monster.get_name()
            if key not in samples:
                samples[key] = {"initial": distance, "closest": distance, "target_acquired": False}
            sample = samples[key]
            sample["closest"] = min(sample["closest"], distance)
            sample["target_acquired"] = sample["target_acquired"] or monster.get_editor_property("TargetActor") == player
        health = player.get_editor_property("curentHealth")
        reached = any(row["initial"] > 1000 and row["closest"] < 250 and row["target_acquired"] for row in samples.values())
        if reached or now - started >= 35:
            finish(result="reached" if reached else "did_not_reach", health=health, samples=samples)
    except Exception:
        finish(result="error", trace=traceback.format_exc(), samples=samples)


handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
