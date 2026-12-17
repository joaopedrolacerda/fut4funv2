import unreal as u
from pathlib import Path
root=Path(__file__).parent
for n in ('Manny','Quinn'):
    mesh=u.load_asset('/Game/Characters/Mannequins/Meshes/SKM_'+n+'_Simple')
    task=u.AssetExportTask()
    task.object=mesh
    task.filename=str(root/(n+'.fbx'))
    task.automated=True
    task.prompt=False
    task.replace_identical=True
    task.exporter=u.SkeletalMeshExporterFBX()
    task.options=u.FbxExportOption()
    task.options.set_editor_property('level_of_detail',False)
    assert u.Exporter.run_asset_export_task(task)
