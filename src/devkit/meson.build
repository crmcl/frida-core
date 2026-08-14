devkit_outputs = [
  'yszint-core.gir',
  'yszint-core.h',
  static_lib_prefix + 'yszint-core' + static_lib_suffix,
  'yszint-core-example.c',
]

if host_toolchain == 'microsoft'
  devkit_outputs += [
    'yszint-core-example.sln',
    'yszint-core-example.vcxproj',
    'yszint-core-example.vcxproj.filters',
  ]
endif

custom_target('core-devkit',
  input: [core_public_h, core_public_vapi, core_public_lib],
  output: devkit_outputs,
  command: [
    mkdevkit,
    'yszint-core',
    f'@host_os@-@host_arch@',
    meson.current_build_dir(),
  ] + devkit_options,
  install: true,
  install_dir: get_option('libdir') / frida_libdir_name / 'devkits' / 'core'
)
