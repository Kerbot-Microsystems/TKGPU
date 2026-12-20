import subprocess as s
f=open('allbuild.log','w')
s.run(['cmake','--build','makebuild','-j','8'],stdout=f,stderr=s.STDOUT,check=True)
with open('suite.txt','w') as f:
 s.run(['ctest','--test-dir','makebuild','-j','4','--timeout','35','--output-on-failure','-R','^(core|widgets|expressions|lists|control|objects|commands|international_text|display_scale|preview_client86|host_abi|host_table_abi|compat_.*|utf8|buffer|abi_layout|raster|canvas_items|rgba_images|photos|fallback_text|legacy_unicode|real_expressions|history|control_input|widget_invoke|control_commands|after_update|styles|ttk_.*|listbox|text_widget|bindings|textvariable|notifier_api|delete_events)$'],stdout=f,stderr=s.STDOUT,check=True)
