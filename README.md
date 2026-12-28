# TimeCode

Time code class for C++: parsing, formatting, arithmetic and conversions

- **Small**: 1 C++ file and 1 header, C++11 or newer, no dependency
- **Drop frame**: dropped frame numbers are handled in parsing, counting and
  arithmetic
- **Any frame rate**: integer frame rates and their 1000/1001 variants, up to
  time stamps with a precision of 1 ns
- **Mixed frame rates**: time codes with different frame rates can be added,
  subtracted, compared and rescaled

Used by [MediaInfoLib](https://github.com/MediaArea/MediaInfoLib) for the time
codes and time stamps of the files it analyzes.

## Usage

Add `TimeCode.cpp` and `TimeCode.h` to your project.

```cpp
#include "TimeCode.h"
#include <iostream>
using namespace ZenLib;

int main()
{
    TimeCode TC("00:00:59;29", 29);        // 30 frames per second, ";" is for drop frame
    ++TC;
    std::cout << TC.ToString() << '\n';    // 00:01:00;02
    std::cout << TC.ToFrames() << '\n';    // 1800
    std::cout << TC.ToSeconds() << '\n';   // 60.06
}
```

**The frame rate is provided as the maximum frame number** (`FramesMax`), i.e.
the frame rate minus 1: 23 for 24 fps, 24 for 25 fps, 29 for 30 fps. The
1000/1001 variants (23.976, 29.97, 59.94...) have the same value plus the
`FPS1001` flag.

## Creating a time code

| From | Example | Result |
|---|---|---|
| Fields | `TimeCode(1, 2, 3, 4, 24)` | `01:02:03:04` |
| Frame count | `TimeCode(107892, 29, TimeCode::DropFrame().FPS1001())` | `01:00:00;00` |
| Seconds | `TimeCode(1.5, 23)` | `00:00:01:12` |
| String | `TimeCode("01:02:03:04", 24)` | `01:02:03:04` |

Accepted strings:

| Format | Example | `ToString()` |
|---|---|---|
| Time code | `00:00:01:12` | `00:00:01:12` |
| Drop frame time code | `00:01:00;02` | `00:01:00;02` |
| Time stamp | `00:00:01.500` | `00:00:01.500` |
| Time stamp with a time base | `00:00:01.12S25` | `00:00:01.12S25` |
| Hours, minutes, seconds, milliseconds | `2.5h`, `90m`, `1.5s`, `1500ms` | `02:30:00`, `01:30:00`, `00:00:01.5`, `00:00:01.500` |
| Frames | `36f` (at 24 fps) | `00:00:01:12` |
| Undefined time code | `--:--:--:--` | `--:--:--:--` |

`;` sets the drop frame flag and also the `FPS1001` flag, except if
`Ignore1001FromDropFrame` is set.

A time code which does not exist, e.g. `00:01:00;00` (dropped) or `00:00:00:25`
at 25 fps, is not valid: check it with `IsValid()`. `IsSet()` is true if the time
code is valid and not undefined.

## Flags

Flags are provided at creation (`TimeCode::DropFrame().FPS1001()`) or set later
(`SetDropFrame()`, `Set1001fps()`...).

| Flag | Meaning |
|---|---|
| `DropFrame` | Drop frame counting |
| `FPS1001` | Frame rate divided by 1.001 |
| `Field` | Frame numbers are field numbers, shown as frame and field (`00:00:01:00.1`) |
| `Wrapped24Hours` | `00:00:00:00` after `23:59:59:24`, instead of `24:00:00:00` |
| `Negative` | Negative time code (`-00:00:01:00`) |
| `Timed` | Time stamp instead of time code (`00:00:01.500`) |

## Arithmetic and conversions

```cpp
TimeCode TC("00:00:10:12", 24);                       // 25 fps
TC += 10;                                             // 00:00:10:22
TC -= TimeCode("00:00:01:00", 24);                    // 00:00:09:22

TC.ToFrames();                                        // 247
TC.ToMilliseconds();                                  // 9880
TC.ToSeconds();                                       // 9.88

TC.ToRescaled(29);                                    // 00:00:09:26, 30 fps
TC.ToRescaled(29, {}, TimeCode::Ceil);                // 00:00:09:27, 30 fps

TimeCode("00:00:01:12", 23) == TimeCode("00:00:01:15", 29); // true, 1.5 seconds
```

`ToRescaled()` rounds to the nearest frame by default, `Floor` and `Ceil` are
also available. Comparisons use hours, minutes, seconds and frames, the 1/1.001
factor is ignored; an unset value is less than any other one. The sum or
difference of time codes with different frame rates has a frame rate in which both
are exact.

## Tests

```sh
make test                       # C++11 and C++17
make test-sanitize              # with AddressSanitizer and UndefinedBehaviorSanitizer
TIMECODE_FULL_TEST=1 make test  # each frame of 24 hours
```

With 17 frame rates from 24 to 120 fps, drop frame or not, each time code is
compared to a simple counter: frame count, string, increment and decrement,
wrap at midnight, conversion to and from seconds. Invalid values, arithmetic with
different frame rates and comparisons are also tested. Bugs not fixed yet are
listed as known bugs.

## Benchmark

```sh
make bench         # this library only
make bench-others  # download, build and compare other libraries, and test their behavior
```

Speed in millions of operations per second, higher is better. 10,007 time codes
spread over 24 hours, in random order, one thread, best of several runs.
Intel Core i7-7800X, Ubuntu 26.04 in WSL 2, GCC 15.2 with `-O2`.

25 fps:

| Library | Parse | Format | Parse, add, format | Increment | Extra size |
|---|---:|---:|---:|---:|---:|
| **This library** | 64.1 | 11.7 | 9.8 | 566.3 | 12.9 KB |
| tcutils | 47.6 | 22.4 | 13.4 | 251.8 | 7.6 KB |
| opentime | 6.7 | 4.4 | 2.5 | - | 16.4 KB |
| libvtc | 30.1 | 4.4 | 3.8 | 102.6 | 5.3 KB |
| libtimecode | 9.6 | 5.0 | 3.3 | 264.3 | 4.2 KB |
| FFmpeg libavutil | 4.7 | 5.2 | 2.4 | - | 12.0 KB |

29.97 fps drop frame:

| Library | Parse | Format | Parse, add, format | Increment | Extra size |
|---|---:|---:|---:|---:|---:|
| **This library** | 58.1 | 9.4 | 8.0 | 577.7 | 12.9 KB |
| tcutils | 45.7 | 21.3 | 12.8 | 244.0 | 7.6 KB |
| opentime | 6.6 | 4.2 | 2.4 | - | 16.4 KB |
| libvtc | 27.4 | 3.9 | 3.4 | 91.7 | 5.3 KB |
| libtimecode | 9.5 | 5.8 | 3.5 | 242.8 | 4.2 KB |
| FFmpeg libavutil | 4.7 | 4.8 | 2.3 | - | 12.0 KB |

- Parse: string to frame count. Format: frame count to string. Parse, add, format:
  100 frames added to a string. Increment: next time code, from the previous one.
- opentime and FFmpeg store a frame count, not hours, minutes, seconds and frames:
  incrementing is only adding 1, there is nothing to measure.
- Extra size: code and data added to a program by "Parse, add, format", compared to
  the same program without it. Unused functions are removed by the linker, the
  standard libraries are not counted.

## Comparison with other libraries

| Library | Pros | Cons |
|---|---|---|
| **This library** | Fastest parsing and increment<br>Any frame rate, drop frame up to 120 fps<br>Calculations with different frame rates<br>Also time stamps, up to 1 ns<br>2 files, no exception, no dependency | Formatting 2 times slower than tcutils<br>One of the biggest (12.9 KB)<br>Frame rate provided as a maximum frame number, unusual<br>A few known bugs (see the tests) |
| [tcutils](https://github.com/DolbyLaboratories/tcutils) | Fastest formatting<br>Strict: invalid content is rejected<br>Conversion to and from audio samples<br>Small (7.6 KB) | Fixed list of frame rates, no 47.95, 59.94 and 119.88<br>C++17, errors are exceptions<br>No calculation with different frame rates<br>No negative values, wraps at 24 or 100 hours |
| [opentime](https://github.com/AcademySoftwareFoundation/OpenTimelineIO) (OpenTimelineIO) | Time ranges and transforms<br>Calculations with different frame rates<br>Widely used in post-production, active | C++17, part of a bigger project<br>Biggest (16.4 KB), slow<br>Time codes up to 60 fps<br>Negative time codes are not formatted, wraps at 24 hours<br>Accepts time codes which do not exist in drop frame (`00:01:00;00`) and more than 59 minutes |
| [libvtc](https://github.com/jthwho/libvtc) | C, small (5.3 KB)<br>Up to 120 fps, other frame rates can be created<br>LTC audio and SMPTE ST 12 ancillary data | Several files to build<br>Validity to be checked by a separate function<br>No negative values, wrong results instead of an error<br>Hours are limited to 255<br>Recent and little used |
| [libtimecode](https://github.com/x42/libtimecode) | C, 1 file and 1 header, smallest (4.2 KB)<br>Any frame rate<br>Subframes, dates and time zones | Copyleft license<br>Drop frame at 29.97 fps only, and 35 wrong time codes per 24 hours (e.g. `00:39:00;00`)<br>Invalid content is changed, without error<br>No commit since 2017 |
| [FFmpeg](https://github.com/FFmpeg/FFmpeg) libavutil | Often already installed<br>Any frame rate, drop frame for multiples of 29.97<br>SMPTE ST 12 and MPEG binary formats | Copyleft license<br>Slowest parsing<br>Frame count limited to 32 bits<br>No calculation, no comparison<br>Accepts time codes which do not exist in drop frame (`00:01:00;00`) and too high values |

Each time code of 24 hours, at 25 fps and 29.97 fps drop frame (also 59.94 fps drop
frame if supported), is parsed, formatted and incremented: all the libraries are
exact, except libtimecode as indicated.

Handling of unusual content, with the usual function of each library:

| Library | `00:01:00;00`<br>(does not exist) | `00:00:00:25`<br>at 25 fps | `00:60:00:00` | `00:00:01:00x` | `24:00:00:00` | `-00:00:01:00` | -25 frames<br>at 25 fps |
|---|---|---|---|---|---|---|---|
| **This library** | Error | Error | Error | Error | Accepted | Accepted | `-00:00:01:00` |
| tcutils | Error | Error | Error | Error | `00:00:00:00` | Error | Error |
| opentime | `00:00:59;28` | Error | `01:00:00:00` | `00:00:01:00` | `00:00:00:00` | Error | Error |
| libvtc | Error | Error | Error | `00:00:01:00` | Accepted | Error | `193:14:23:16` |
| libtimecode | `00:01:00;02` | `00:00:01:00` | `01:00:00:00` | `00:00:01:00` | `00:00:00:00` | `00:00:01:00` | `00:00:-1:00` |
| FFmpeg libavutil | `00:00:59;28` | `00:00:01:00` | `01:00:00:00` | `00:00:01:00` | Accepted | `00:00:01:00` | `-00:00:01:00` |

| Library | License | Version tested |
|---|---|---|
| **This library** | MIT | |
| tcutils | BSD-3-Clause | c610de6 |
| opentime | Apache-2.0 | 8d601ce |
| libvtc | MIT | 9ac0f87 |
| libtimecode | LGPL-3.0-or-later | 85af0c9 |
| FFmpeg libavutil | LGPL-2.1-or-later | d669cfd |

## License

[MIT](LICENSE)
