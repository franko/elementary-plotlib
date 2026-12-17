
foreach name : ['drawable', 'geometry-copy', 'plot-storage', 'group', 'legend', 'plot-typography',
                'plot-log-curve', 'window-navigation', 'image-buffer', 'font-initialization', 'plot-theme']
    regression = executable('test-' + name, 'test-' + name + '.cpp',
        dependencies: libelem_dep,
        cpp_args: libelem_cflags)
    test(name, regression, suite: 'core')
endforeach

custom_ticks_test = executable('test-custom-ticks', ['test-custom-ticks.cpp', 'test-custom-ticks-c.c'],
    dependencies: libelemwin_dep, cpp_args: libelem_cflags, c_args: libelem_cflags)
test('custom-ticks', custom_ticks_test, suite: 'core')

series_test = executable('test-series', ['test-series.cpp', 'test-series-c.c'],
    dependencies: libelemwin_dep, cpp_args: libelem_cflags, c_args: libelem_cflags)
test('series', series_test, suite: 'core')

# Build the binning tests without linking the plotting library.
histogram_math = executable('test-histogram-math', ['test-histogram-math.cpp', '../src/histogram.cpp'],
    include_directories: libelem_include)
test('histogram-math', histogram_math, suite: 'core')

qq_math = executable('test-normal-qq-math', ['test-normal-qq-math.cpp', '../src/normal_qq.cpp'],
    include_directories: libelem_include)
test('normal-qq-math', qq_math, suite: 'core')

theme_colors_test = executable('test-theme-colors', ['test-theme-colors.cpp', 'test-theme-colors-c.c'],
    dependencies: libelem_dep, cpp_args: libelem_cflags, c_args: libelem_cflags)
test('theme-colors', theme_colors_test, suite: 'core')

foreach name : ['public-ownership', 'public-group']
    public_api = executable('test-' + name, 'test-' + name + '.cpp',
        dependencies: libelemwin_dep,
        cpp_args: libelem_cflags)
    test(name, public_api, suite: 'core')
endforeach

image_export_test = executable('test-image-export', 'test-image-export.cpp',
    dependencies: libelemwin_dep, cpp_args: libelem_cflags)
test('image-export', image_export_test, suite: 'core')

window_tests = [
    {'name': 'test-window', 'sources': 'test-window.cpp'},
    {'name': 'test-window-gc', 'sources': 'test-window-gc.cpp'},
    {'name': 'test-window-gc-1', 'sources': 'test-window-gc-1.cpp'},
    {'name': 'test-window-close', 'sources': 'test-window-close.cpp'},
    {'name': 'test-window-no-init', 'sources': 'test-window-no-init.cpp'},
    {'name': 'test-window-auto', 'sources': 'test-window-auto.cpp'},
    {'name': 'test-window-set-layout', 'sources': 'test-window-set-layout.cpp'},
    {'name': 'test-window-pushlayer', 'sources': 'test-window-pushlayer.cpp'},
    {'name': 'test-window-function', 'sources': 'test-window-function.cpp'},
    {'name': 'test-window-markers', 'sources': 'test-window-markers.cpp'},
    {'name': 'test-window-anim', 'sources': 'test-window-anim.cpp'},
    {'name': 'test-window-many', 'sources': 'test-window-many.cpp'},
    {'name': 'test-custom-render-pipeline', 'sources': 'test-custom-render-pipeline.cpp'},
    {'name': 'test-window-outline', 'sources': 'test-window-outline.cpp'},
    {'name': 'test-plot-legend', 'sources': 'test-plot-legend.cpp'},
    {'name': 'test-plot-legend-2', 'sources': 'test-plot-legend-2.cpp'},
    {'name': 'test-plot-copy', 'sources': 'test-plot-copy.cpp'},
    {'name': 'test-plot-dash-lines', 'sources': 'test-plot-dash-lines.cpp'},
    {'name': 'test-plot-log-path', 'sources': 'test-plot-log-path.cpp'},
    {'name': 'test-bezier', 'sources': 'test-bezier.cpp'},
    {'name': 'test-write-svg', 'sources': 'test-write-svg.cpp'},
    {'name': 'test-plot-histogram', 'sources': 'test-plot-histogram.cpp'},
    {'name': 'test-plot-group', 'sources': 'test-plot-group.cpp'},
    {'name': 'test-plot-show', 'sources': 'test-plot-show.cpp'},
    {'name': 'test-plot-show-2', 'sources': 'test-plot-show-2.cpp'},
    {'name': 'test-plot-function-c', 'sources': 'test-plot-function-c.c'},
    {'name': 'test-window-c', 'sources': 'test-window-c.c'},
    {'name': 'test-bezier-c', 'sources': 'test-bezier-c.c'},
    {'name': 'test-plot-dash-lines-c', 'sources': 'test-plot-dash-lines-c.c'},
    {'name': 'test-plot-show-c', 'sources': 'test-plot-show-c.c'},
    {'name': 'test-window-markers-c', 'sources': 'test-window-markers-c.c'},
]

foreach test : window_tests
    executable(test['name'], test['sources'],
        include_directories: libelem_include,
        dependencies: libelemwin_dep,
        cpp_args: libelem_cflags,
        gui_app: false)
endforeach

if enable_lua
    executable('lua-run', 'lua-run.cpp',
        include_directories: libelem_include,
        dependencies: [lua_dep, sol_dep, libelemlua_dep],
        cpp_args: libelem_cflags,
        gui_app: false
    )

    executable('lua-run-c', 'lua-run-c.c',
        include_directories: libelem_include,
        dependencies: [lua_dep, sol_dep, libelemlua_dep],
        cpp_args: libelem_cflags,
        gui_app: false
    )
endif
