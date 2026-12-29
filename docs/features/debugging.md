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
