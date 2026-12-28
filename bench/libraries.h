// SPDX-License-Identifier: MIT
// Same interface for each compared library: string to frame count, frame count to string,
// string + 100 frames to string, increment frame by frame
// LIBRARY selects only one of them (for the size of the code), else all are included
#pragma once
#include <cstdint>
#include <cstdio>
#include <string>
#if defined(LIBRARY)
    #define WITH(INDEX) (LIBRARY == INDEX)
#elif defined(BENCH_OTHERS)
    #define WITH(INDEX) 1
#else
    #define WITH(INDEX) (INDEX == 0)
#endif

enum rate { FPS25, FPS2997DF, FPS5994DF, Rate_Max };

static const int64_t Invalid = INT64_MIN;
static std::string String; // For the functions returning a string
[[maybe_unused]] static char Buffer[64]; // For the functions using a buffer provided by the caller

struct library
{
    const char* Name;
    int64_t (*Parse)(const char* Value, rate Rate);     // Invalid if there is an error
    const char* (*Format)(int64_t Frames, rate Rate);   // Empty if there is an error
    const char* (*Offset)(const char* Value, rate Rate);
    int64_t (*Increment)(int64_t Count, rate Rate);     // From 0, NULL if time codes are stored as a frame count
    int Rates;                                          // Count of supported frame rates, from the ones above
};

#if WITH(0)
#include "../TimeCode.h"
namespace mediaarea
{
    using ZenLib::TimeCode;
    static uint32_t max(rate Rate) { return Rate == FPS25 ? 24 : Rate == FPS2997DF ? 29 : 59; }
    static TimeCode::flags flags(rate Rate) { return Rate == FPS25 ? TimeCode::flags() : TimeCode::DropFrame().FPS1001(); }
    static int64_t parse(const char* Value, rate Rate) { TimeCode TC(Value, max(Rate)); return TC.IsSet() ? TC.ToFrames() : Invalid; }
    static const char* format(int64_t Frames, rate Rate) { String = TimeCode(Frames, max(Rate), flags(Rate)).ToString(); return String.c_str(); }
    static const char* offset(const char* Value, rate Rate) { TimeCode TC(Value, max(Rate)); TC += 100; String = TC.ToString(); return String.c_str(); }
    static int64_t increment(int64_t Count, rate Rate) { TimeCode TC((int64_t)0, max(Rate), flags(Rate)); while (Count--) ++TC; return TC.ToFrames(); }
    static const library Library = { "**This library**", parse, format, offset, increment, 3 };
}
#endif

#if WITH(1)
#include <tcutils/Timecode.h>
namespace tcutils
{
    using namespace Dolby::TcUtils;
    // 59.94 is not supported
    static Framerate fps(rate Rate) { return Rate == FPS25 ? Framerate::FPS_25 : Rate == FPS2997DF ? Framerate::FPS_2997DF : Framerate::UNDEFINED; }
    static int64_t parse(const char* Value, rate Rate) { try { return Timecode(fps(Rate), Value).ToFrames().GetValue(); } catch (const std::exception&) { return Invalid; } }
    static const char* format(int64_t Value, rate Rate) { try { String = Timecode(fps(Rate), Frames(Value)).ToString(); } catch (const std::exception&) { String.clear(); } return String.c_str(); }
    static const char* offset(const char* Value, rate Rate) { String = Timecode(fps(Rate), Frames(Timecode(fps(Rate), Value).ToFrames().GetValue() + 100)).ToString(); return String.c_str(); }
    static int64_t increment(int64_t Count, rate Rate) { Timecode TC(fps(Rate), Frames(0)); while (Count--) ++TC; return TC.ToFrames().GetValue(); }
    static const library Library = { "tcutils", parse, format, offset, increment, 2 };
}
#endif

#if WITH(2)
#include "opentime/rationalTime.h"
namespace otio
{
    using namespace opentime;
    static double fps(rate Rate) { return Rate == FPS25 ? 25 : (Rate == FPS2997DF ? 30000 : 60000) / 1001.0; }
    static int64_t parse(const char* Value, rate Rate) { ErrorStatus Error; RationalTime TC = RationalTime::from_timecode(Value, fps(Rate), &Error); return is_error(Error) ? Invalid : (int64_t)TC.value(); }
    static const char* format(int64_t Frames, rate Rate) { String = RationalTime((double)Frames, fps(Rate)).to_timecode(); return String.c_str(); }
    static const char* offset(const char* Value, rate Rate) { String = (RationalTime::from_timecode(Value, fps(Rate)) + RationalTime(100, fps(Rate))).to_timecode(); return String.c_str(); }
    static const library Library = { "opentime", parse, format, offset, NULL, 3 };
}
#endif

#if WITH(3)
#include <vtc/convert.h>
#include <vtc/math.h>
#include <vtc/string.h>
namespace libvtc
{
    static const VtcFormat* fps(rate Rate) { return Rate == FPS25 ? &VTC_FORMAT_25 : Rate == FPS2997DF ? &VTC_FORMAT_29_97_DF : &VTC_FORMAT_59_94_DF; }
    // The frame number is not checked by the parser, there is a separate function
    static int64_t parse(const char* Value, rate Rate)
    {
        VtcTimecode TC; uint64_t Frames;
        return vtc_timecode_from_string_with_format(&TC, Value, fps(Rate)) || vtc_timecode_validate(&TC) || vtc_timecode_to_frames(&TC, &Frames) ? Invalid : (int64_t)Frames;
    }
    static const char* format(int64_t Frames, rate Rate)
    {
        VtcTimecode TC;
        *Buffer = '\0';
        if (!vtc_timecode_from_frames(&TC, fps(Rate), (uint64_t)Frames))
            vtc_timecode_to_string(&TC, &VTC_STR_FMT_SMPTE, Buffer, sizeof(Buffer));
        return Buffer;
    }
    static const char* offset(const char* Value, rate Rate)
    {
        VtcTimecode TC;
        *Buffer = '\0';
        if (!vtc_timecode_from_string_with_format(&TC, Value, fps(Rate)) && !vtc_timecode_add_frames(&TC, 100))
            vtc_timecode_to_string(&TC, &VTC_STR_FMT_SMPTE, Buffer, sizeof(Buffer));
        return Buffer;
    }
    static int64_t increment(int64_t Count, rate Rate)
    {
        VtcTimecode TC; uint64_t Frames = 0;
        vtc_timecode_from_frames(&TC, fps(Rate), 0);
        while (Count--)
            vtc_timecode_increment(&TC);
        vtc_timecode_to_frames(&TC, &Frames);
        return (int64_t)Frames;
    }
    static const library Library = { "libvtc", parse, format, offset, increment, 3 };
}
#endif

#if WITH(4)
#include "timecode/timecode.h"
namespace libtimecode
{
    static const TimecodeRate* fps(rate Rate) { return Rate == FPS25 ? timecode_FPS25 : timecode_FPS2997DF; } // 59.94 drop frame is not supported
    static const char* to_string(const TimecodeTime& TC, rate Rate)
    {
        timecode_time_to_string(Buffer, &TC); // Always with ':'
        if (Rate != FPS25)
            Buffer[8] = ';';
        return Buffer;
    }
    static int64_t parse(const char* Value, rate Rate) { TimecodeTime TC; timecode_parse_time(&TC, fps(Rate), Value); return timecode_to_framenumber(&TC, fps(Rate)); }
    static const char* format(int64_t Frames, rate Rate) { TimecodeTime TC; timecode_framenumber_to_time(&TC, fps(Rate), Frames); return to_string(TC, Rate); }
    static const char* offset(const char* Value, rate Rate)
    {
        TimecodeTime TC;
        timecode_parse_time(&TC, fps(Rate), Value);
        timecode_framenumber_to_time(&TC, fps(Rate), timecode_to_framenumber(&TC, fps(Rate)) + 100);
        return to_string(TC, Rate);
    }
    static int64_t increment(int64_t Count, rate Rate)
    {
        TimecodeTime TC;
        timecode_framenumber_to_time(&TC, fps(Rate), 0);
        while (Count--)
            timecode_time_increment(&TC, fps(Rate));
        return timecode_to_framenumber(&TC, fps(Rate));
    }
    static const library Library = { "libtimecode", parse, format, offset, increment, 2 };
}
#endif

#if WITH(5)
extern "C" {
#include "libavutil/timecode.h"
}
namespace ffmpeg
{
    static AVRational fps(rate Rate) { if (Rate == FPS25) return { 25, 1 }; return { Rate == FPS2997DF ? 30000 : 60000, 1001 }; }
    static int64_t parse(const char* Value, rate Rate) { AVTimecode TC; return av_timecode_init_from_string(&TC, fps(Rate), Value, NULL) < 0 ? Invalid : TC.start; }
    static const char* format(int64_t Frames, rate Rate)
    {
        AVTimecode TC;
        av_timecode_init(&TC, fps(Rate), (Rate == FPS25 ? 0 : AV_TIMECODE_FLAG_DROPFRAME) | AV_TIMECODE_FLAG_ALLOWNEGATIVE, 0, NULL);
        return av_timecode_make_string(&TC, Buffer, (int)Frames);
    }
    static const char* offset(const char* Value, rate Rate) { AVTimecode TC; av_timecode_init_from_string(&TC, fps(Rate), Value, NULL); return av_timecode_make_string(&TC, Buffer, 100); }
    static const library Library = { "FFmpeg libavutil", parse, format, offset, NULL, 3 };
}
#endif

static const library* const Libraries[] =
{
#if WITH(0)
    &mediaarea::Library,
#endif
#if WITH(1)
    &tcutils::Library,
#endif
#if WITH(2)
    &otio::Library,
#endif
#if WITH(3)
    &libvtc::Library,
#endif
#if WITH(4)
    &libtimecode::Library,
#endif
#if WITH(5)
    &ffmpeg::Library,
#endif
    NULL
};

// Simple counter, the reference
struct counter
{
    int Fps, Drop, H = 0, M = 0, S = 0, F = 0;
    explicit counter(rate Rate) : Fps(Rate == FPS25 ? 25 : Rate == FPS2997DF ? 30 : 60), Drop(Rate == FPS25 ? 0 : Fps / 15) {}
    void next()
    {
        if (++F < Fps) return;
        F = 0;
        if (++S < 60) return;
        S = 0;
        if (++M == 60) { M = 0; H++; }
        if (M % 10) F = Drop;
    }
    std::string str() const { char Out[64]; snprintf(Out, sizeof(Out), "%02d:%02d:%02d%c%02d", H, M, S, Drop ? ';' : ':', F); return Out; }
};
