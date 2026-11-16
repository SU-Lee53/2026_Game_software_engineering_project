from pathlib import Path
import sys,json,unittest,importlib.util,time
sys.dont_write_bytecode=True
ROOT=Path(__file__).resolve().parents[3]
OUT=ROOT/'Resource/IndustrialLowPoly';reports=[]
for name in ['test_resource_pack','test_city_layout']:
    path=ROOT/'tests'/(name+'.py');spec=importlib.util.spec_from_file_location(name,path);module=importlib.util.module_from_spec(spec);spec.loader.exec_module(module)
    suite=unittest.defaultTestLoader.loadTestsFromModule(module)
    with (OUT/'Logs'/('city_delivery_'+name+'.log')).open('w',encoding='utf-8') as stream:
        result=unittest.TextTestRunner(stream=stream,verbosity=2).run(suite)
    reports.append({'module':str(path.relative_to(ROOT)),'tests_run':result.testsRun,'failures':[{'test':str(case),'trace':trace} for case,trace in result.failures],'errors':[{'test':str(case),'trace':trace} for case,trace in result.errors],'skipped':len(result.skipped),'pass':result.wasSuccessful()})
    print('EXISTING_CHECKS',name,result.testsRun,'tests',len(result.failures),'failures',len(result.errors),'errors',flush=True)
(OUT/'Documentation/CityIntegrationChecks.json').write_text(json.dumps({'scope':'Existing numeric integration checks, no build/run/screen capture','note':'Runtime inventory and source hashes require regeneration after City asset delivery. Runtime binding is a separate integration task; inspect the per-test results below.','suites':reports},ensure_ascii=False,indent=2)+'\n',encoding='utf-8-sig',newline='\r\n')