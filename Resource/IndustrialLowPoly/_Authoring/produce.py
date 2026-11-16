import sys, json, traceback
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import common as C
import tempfile, os
tempfile.tempdir=str(C.ROOT/'_Temp')
os.environ['TMP']=tempfile.tempdir
os.environ['TEMP']=tempfile.tempdir
C.bpy.context.preferences.filepaths.temporary_directory=tempfile.tempdir
C.bpy.context.preferences.filepaths.save_version=0
if 'NONE' in C.bpy.context.preferences.filepaths.bl_rna.properties['file_preview_type'].enum_items.keys(): C.bpy.context.preferences.filepaths.file_preview_type='NONE'
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ['humans']
category=args[0]
try:
    print('ASSET_PRODUCTION_START',category,flush=True)
    C.materials()
    module=__import__(category)
    module.build()
    C.write_json('Documentation/Catalog_'+category+'.json',C.CATALOG)
    print('ASSET_PRODUCTION_COMPLETE',category,len(C.CATALOG),flush=True)
except Exception:
    traceback.print_exc()
    raise