# Finding problems

## Log

```cpp
ENGINE_INFO("Loaded {} in {:.1f} ms", name, milliseconds);
```

Levels: `ENGINE_TRACE`, `ENGINE_INFO`, `ENGINE_WARN`, `ENGINE_ERROR`, `ENGINE_FATAL`.
The text follows [`std::format`](https://en.cppreference.com/w/cpp/utility/format/spec).
Engine code uses `ENGINE_CORE_INFO` and so on. The `dist` build has no log.

## Asserts

```cpp
ENGINE_ASSERT(index < count, "Index {} is out of range", index);
```

They stop the program in debug builds and do not exist in the others. Use them for
mistakes in the code. For a missing file or wrong user input, log an error and go on.

## Speed

Press **F3** in any application. The overlay shows frames per second, the time of the processor
and the GPU, draw calls, triangles, memory, and the GPU time of every render pass.

For numbers that you can compare, let the program run alone and print its medians:

```bash
./build/release/bin/Sandbox --headless --size 1920x1080 --frames 600 --stats
```

## Rendering mistakes

In debug builds the graphics driver reports wrong calls, and the log shows them. Other builds
do it with `--graphics-debug`. Every render pass and object has a name, which also appears in
tools such as RenderDoc.

Image tests compare with `Tests/references/`. After a failure, `Tests/output/` has the new image
and the difference. If the new image is right, accept it:

```bash
ENGINE_UPDATE_REFERENCES=1 ctest --preset debug -R "Image: textured cube"
```

## Memory errors

```bash
cmake --preset asan
cmake --build --preset asan
ctest --preset asan
```

This build stops at the first memory error or undefined behaviour and shows where it is.
It also reports leaks when the program ends. `Tests/lsan.supp` hides leaks of the graphics
driver and the desktop libraries. Never add our own code to that file.

## Profiler

Mark the code to measure:

```cpp
void Update()
{
	ENGINE_PROFILE_FUNCTION();
	{
		ENGINE_PROFILE_SCOPE("Sort");
		...
	}
}
```

The `release` build then sends times to [Tracy](https://github.com/wolfpld/tracy) 0.15.1.
Use exactly this version of the Tracy program. Nothing is recorded until it connects.
In the other builds the marks do nothing.
