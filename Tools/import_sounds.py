# Runs in UnrealEditor-Cmd: imports only the sounds of the factory, everything else stays as it is.
import glob
import os
import unreal

RAW = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Intermediate", "RawAssets")
for path in glob.glob(os.path.join(RAW, "S_F*.wav")):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = "/Game/Audio"
    t.automated = True
    t.replace_existing = True
    t.save = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    unreal.log("KOP sound " + os.path.basename(path))