
{
	"main": "demo_canvas2d_basic.cpp",
	"output": "demo_canvas2d_basic.wasm",
	"args": [
		'clang++',
		'-std=c++20',
		'-O2',
		'-I', '/system/autogen/include',
		'-I', '/system/fetch/include',
		'-I', '/githubProjects/canvas/include',
		'-I', '/githubProjects/canvas',
		'-pthread',
		'-fno-exceptions',
		'-fno-rtti',
		'-matomics',
		'-mbulk-memory',
		'-ffast-math',
		
		'-Wl,--no-entry',
		'-Wl,--shared-memory',
		'-Wl,--import-memory',
		'-Wl,--max-memory=268435456',
		'-Wl,--no-check-features',
		'-Wl,--allow-undefined',
		'-Wl,--export=__stack_pointer',

		//ADD THESE WRAPPER FLAGS:
		"-Wl,--wrap=malloc",
		"-Wl,--wrap=free",
		"-Wl,--wrap=realloc",
		"-Wl,--wrap=calloc",
		"-Wl,--wrap=aligned_alloc",     // <-- ADD THIS
		"-Wl,--wrap=posix_memalign",     // <-- ADD THIS
		//"-Wl,--wrap=cout",  

		'-D','WASM',
		//'-Wl,--export-all'
	]
}