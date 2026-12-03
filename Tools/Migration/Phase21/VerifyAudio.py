"""Record the engine master output while movement and a shot use real gameplay input."""
import array
import json
import os
import time
import traceback
import wave

import unreal as ue

ue.EditorPythonScripting.set_keep_python_script_alive(True)
editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
game = ue.GameplayStatics
saved = ue.Paths.project_saved_dir()
phase = 32 if "-OutpostPhase32Audio" in ue.SystemLibrary.get_command_line() else 21
recording_name = f"Phase{phase}_Mixer"
recording = os.path.join(saved, "BouncedWavFiles", recording_name + ".wav")
summary = os.path.join(saved, f"phase{phase}_audio.json")
audio = ue.get_default_object(ue.load_class(None, "/Script/AudioMixer.AudioMixerBlueprintLibrary"))
subsystems = ue.get_default_object(ue.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
shoot = ue.load_asset("/Game/Inputs/Actions/IA_ShootBullet")
move = ue.load_asset("/Game/Inputs/Actions/IA_Move")
if os.path.exists(recording):
    os.remove(recording)
started = None
stopped = False
clip = None
peak_speed = 0.0
deadline = time.monotonic() + 45


def finish(**result):
    with open(summary, "w", encoding="utf8") as report:
        json.dump(result, report)
    ue.unregister_slate_post_tick_callback(handle)
    level.editor_request_end_play()
    ue.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global started, stopped, clip, peak_speed
    try:
        if time.monotonic() > deadline:
            finish(result="timeout", peak_speed=peak_speed, clip_before=clip)
            return
        world = editor.get_game_world()
        pawn = game.get_player_pawn(world, 0) if world else None
        if not pawn or game.get_time_seconds(world) < 2:
            return
        active = pawn.get_editor_property("ActiveWeapon")
        if not active:
            return
        controller = game.get_player_controller(world, 0)
        subsystem = subsystems.call_method("GetLocalPlayerSubsystem", args=(controller, ue.EnhancedInputLocalPlayerSubsystem))
        pawn.set_editor_property("can_be_damaged", False)
        now = time.monotonic()
        if started is None:
            audio.call_method("StartRecordingOutput", args=(world, 4.0, None))
            clip = active.get_editor_property("CurrentClip")
            subsystem.inject_input_vector_for_action(shoot, ue.Vector(1, 0, 0), [], [])
            started = now
        if now - started < 4:
            subsystem.inject_input_vector_for_action(move, ue.Vector(0, 1, 0), [], [])
            peak_speed = max(peak_speed, pawn.get_velocity().length())
            return
        if not stopped:
            audio.call_method("StopRecordingOutput", args=(world, ue.AudioRecordingExportType.WAV_FILE, recording_name, "", None, None))
            stopped = True
            return
        if os.path.exists(recording) and os.path.getsize(recording) > 44:
            try:
                with wave.open(recording, "rb") as output:
                    samples = array.array("h", output.readframes(output.getnframes()))
                    peak = max((abs(value) for value in samples), default=0)
                    finish(result="mixed" if peak else "silent", frames=output.getnframes(),
                           peak=peak, peak_speed=peak_speed, clip_before=clip,
                           clip_after=active.get_editor_property("CurrentClip"))
            except (EOFError, wave.Error):
                return
    except Exception:
        finish(result="error", trace=traceback.format_exc())


handle = ue.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
