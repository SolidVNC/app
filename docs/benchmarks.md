# Benchmarks

`native/bench/bench_touch.cpp` measures the time for one touch with synthetic
movements. The computer was an x86_64 server processor, with GCC 13 and the
release build.

| Movement | Time for each touch |
| --- | --- |
| Move the picture with one finger | 6 ns |
| Move the pointer as a trackpad | 13 ns |
| Pinch | 23 ns |

A telephone reports a maximum of 240 touches in one second. Thus the time for
touches is not important, and the code uses the simple solution.

The most important work is the copy of the pixels to the texture. The app
copies only the areas that changed. The benchmarks of the picture decoders are
in the core.

To measure again:

```sh
cmake -S native -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSOLIDVNC_APP_BENCH=ON
cmake --build build --target bench_touch && build/bench_touch
```
