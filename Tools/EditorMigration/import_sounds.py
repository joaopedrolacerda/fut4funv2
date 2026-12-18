"""Import (or reimport) the WAVs in Sources/Audio into /Game/Fut4Fun/Audio.

Run from UnrealEditor-Cmd with -run=pythonscript, with the Editor for this project closed:
    UnrealEditor-Cmd.exe fut4fun.uproject -run=pythonscript -script=Tools/EditorMigration/import_sounds.py -unattended -nop4 -nosplash
Existing sounds are replaced by their source file, so regenerate the WAVs first when changing them.
"""
from pathlib import Path
import unreal as u

ROOT = "/Game/Fut4Fun/Audio"
SOURCES = Path(__file__).resolve().parent / "Sources" / "Audio"
LIB = u.EditorAssetLibrary

# Sounds built by make_sounds.py from the recordings (and their numbered takes) are always refreshed; the migrated ones only when missing.
GENERATED = {"Kick", "KickHard", "Receive", "Tap", "Net", "Whistle", "WhistleEnd", "Ooh"}

tasks = []
for src in sorted(SOURCES.glob("S_*.wav")):
    if src.stem[2:].rstrip("0123456789") not in GENERATED and LIB.does_asset_exist(ROOT + "/" + src.stem):
        continue
    task = u.AssetImportTask()
    for prop, value in dict(filename=str(src), destination_path=ROOT, automated=True,
                            replace_existing=True, save=True).items():
        task.set_editor_property(prop, value)
    tasks.append(task)
if tasks:
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

failed = [t.get_editor_property("filename") for t in tasks if not list(t.get_editor_property("imported_object_paths"))]
crowd = LIB.load_asset(ROOT + "/S_Crowd")
if crowd and not crowd.get_editor_property("looping"):
    crowd.set_editor_property("looping", True)
    LIB.save_loaded_asset(crowd, False)
if failed:
    u.log_error("Fut4Fun sounds FAILED " + ", ".join(failed))
else:
    u.log("Fut4Fun sounds OK %d" % len(tasks))
