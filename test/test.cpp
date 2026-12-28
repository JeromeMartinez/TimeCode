// SPDX-License-Identifier: MIT
// Tests of the TimeCode class
// Each frame of the first 70 minutes and of 10 minutes around midnight is compared to a simple counter,
// each frame of 24 hours if the environment variable TIMECODE_FULL_TEST is set
#include "../TimeCode.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace ZenLib;

#ifdef TIMECODE_QUICK_TEST // Less time codes, for slow builds (sanitizers...)
static const bool Quick = true;
#else
static const bool Quick = false;
#endif

//---------------------------------------------------------------------------
static int Count = 0;
static int Failed = 0;

static void check(bool Result, const std::string& Name)
{
    Count++;
    if (!Result && ++Failed <= 20)
        std::printf("FAILED: %s\n", Name.c_str());
}

static void check(const std::string& Result, const std::string& Expected, const std::string& Name)
{
    check(Result == Expected, Name + ", got \"" + Result + "\" instead of \"" + Expected + '"');
}

static void check(int64_t Result, int64_t Expected, const std::string& Name)
{
    check(Result == Expected, Name + ", got " + std::to_string(Result) + " instead of " + std::to_string(Expected));
}

//---------------------------------------------------------------------------
struct rate
{
    uint32_t FrameRate;
    bool Is1001;
    uint32_t Dropped; // Count of frame numbers dropped each minute except each 10 minutes, 0 if not drop frame

    uint32_t FramesMax() const { return FrameRate - 1; }
    TimeCode::flags Flags(bool Wrapped = false) const { return TimeCode::DropFrame(Dropped != 0).FPS1001(Is1001).Wrapped24Hours(Wrapped); }
    std::string Name() const { return std::to_string(FrameRate) + (Is1001 ? "/1.001" : "") + (Dropped ? " drop frame" : ""); }
};

static const rate Rates[] =
{
    {  24, false, 0 }, {  24, true, 0 },
    {  25, false, 0 },
    {  30, false, 0 }, {  30, true, 0 }, {  30, false, 2 }, {  30, true, 2 },
    {  48, false, 0 }, {  48, true, 0 },
    {  50, false, 0 },
    {  60, false, 0 }, {  60, true, 0 }, {  60, true, 4 },
    { 100, false, 0 },
    { 120, false, 0 }, { 120, true, 0 }, { 120, true, 8 },
};

//---------------------------------------------------------------------------
// Counter knowing nothing about formulas: next frame number, skipping the dropped ones
struct counter
{
    uint32_t H = 0, M = 0, S = 0, F = 0;

    void Next(const rate& Rate)
    {
        if (++F < Rate.FrameRate)
            return;
        F = 0;
        if (++S < 60)
            return;
        S = 0;
        if (++M == 60)
        {
            M = 0;
            H++;
        }
        if (M % 10)
            F = Rate.Dropped;
    }

    std::string ToString(const rate& Rate) const
    {
        char Buffer[32];
        std::snprintf(Buffer, sizeof(Buffer), Rate.FrameRate > 100 ? "%02u:%02u:%02u%c%03u" : "%02u:%02u:%02u%c%02u", (unsigned)H, (unsigned)M, (unsigned)S, Rate.Dropped ? ';' : ':', (unsigned)F);
        return Buffer;
    }
};

//---------------------------------------------------------------------------
static void test_each_frame(const rate& Rate, bool Full)
{
    const std::string Name = Rate.Name() + ", ";
    counter Counter;
    TimeCode Incremented(0, 0, 0, 0, Rate.FramesMax(), Rate.Flags());
    TimeCode Wrapped(0, 0, 0, 0, Rate.FramesMax(), Rate.Flags(true));
    TimeCode Previous;
    std::string FirstOfDay = Counter.ToString(Rate);
    for (int64_t Frame = 0; Counter.H < 24 || Counter.M < 5; Frame++)
    {
        const bool Checked = Full || (Counter.H == 0 && (!Quick || Counter.M < 12)) || (Counter.H == 1 && Counter.M < (Quick ? 2U : 10U)) || (Counter.H == 23 && Counter.M >= 55) || Counter.H >= 24;
        if (Checked)
        {
            const std::string Text = Counter.ToString(Rate);
            const std::string Here = Name + Text + ", ";

            // Frame count
            const TimeCode FromFrames(Frame, Rate.FramesMax(), Rate.Flags());
            const TimeCode FromFields(Counter.H, (uint8_t)Counter.M, (uint8_t)Counter.S, Counter.F, Rate.FramesMax(), Rate.Flags());
            check(FromFrames.ToString(), Text, Here + "from frames");
            check(FromFields.ToString(), Text, Here + "from fields");
            check(FromFields.ToFrames(), Frame, Here + "to frames");

            // String
            const TimeCode FromString(Text, Rate.FramesMax(), Rate.Flags(), true);
            check(FromString.ToFrames(), Frame, Here + "from string");

            // Increment, decrement
            check(Incremented.ToString(), Text, Here + "increment");
            if (Previous.IsSet())
            {
                TimeCode Decremented(FromFields);
                --Decremented;
                check(Decremented.ToString(), Previous.ToString(), Here + "decrement");
                check(Previous < FromFields && FromFields > Previous && Previous != FromFields, Here + "comparison with the previous one");
            }
            Previous = FromFields;

            // Midnight
            if (Counter.H >= 24)
            {
                counter NextDay(Counter);
                NextDay.H -= 24;
                check(Wrapped.ToString(), NextDay.ToString(Rate), Here + "increment, wrapped");
                check(TimeCode(Frame, Rate.FramesMax(), Rate.Flags(true)).ToString(), NextDay.ToString(Rate), Here + "from frames, wrapped");
            }

            // Real time: Frame * 1.001 / FrameRate
            const double Seconds = (double)Frame * (Rate.Is1001 ? 1001 : 1000) / (1000.0 * Rate.FrameRate);
            const double Difference = FromFields.ToSeconds() - Seconds;
            check(Difference < 0.000001 && Difference > -0.000001, Here + "to seconds");
            check(TimeCode(FromFields.ToSeconds(), Rate.FramesMax(), Rate.Flags()).ToFrames(), Frame, Here + "from seconds, nearest");
            check(TimeCode(FromFields.ToSeconds(), Rate.FramesMax(), Rate.Flags(), true).ToFrames(), Frame, Here + "from seconds, truncated");
            check(TimeCode(Seconds + 0.49 / Rate.FrameRate, Rate.FramesMax(), Rate.Flags()).ToFrames(), Frame, Here + "from seconds, just before the half of the frame");
            check(TimeCode(Seconds + 0.99 / Rate.FrameRate, Rate.FramesMax(), Rate.Flags(), true).ToFrames(), Frame, Here + "from seconds, just before the end of the frame");
        }
        else
            Previous = TimeCode();

        Counter.Next(Rate);
        ++Incremented;
        ++Wrapped;
    }
}

//---------------------------------------------------------------------------
static void test_invalid()
{
    for (const rate& Rate : Rates)
    {
        const std::string Name = "invalid, " + Rate.Name();
        const std::string Separator(1, Rate.Dropped ? ';' : ':');
        check(!TimeCode(0, 60, 0, 0, Rate.FramesMax(), Rate.Flags()).IsValid(), Name + ", 60 minutes");
        check(!TimeCode(0, 0, 60, 0, Rate.FramesMax(), Rate.Flags()).IsValid(), Name + ", 60 seconds");
        check(!TimeCode(0, 0, 0, Rate.FrameRate, Rate.FramesMax(), Rate.Flags()).IsValid(), Name + ", frame number too high");
        check(!TimeCode("00:60:00" + Separator + "00", Rate.FramesMax()).IsValid(), Name + ", 60 minutes, string");
        check(!TimeCode("00:00:60" + Separator + "00", Rate.FramesMax()).IsValid(), Name + ", 60 seconds, string");
        check(!TimeCode("00:00:00" + Separator + std::to_string(Rate.FrameRate), Rate.FramesMax()).IsValid(), Name + ", frame number too high, string");
        for (uint8_t Minute = 0; Minute < 60; Minute++)
            for (uint32_t Frame = 0; Frame <= Rate.Dropped; Frame++)
                check(TimeCode(0, Minute, 0, Frame, Rate.FramesMax(), Rate.Flags()).IsValid() == (!(Minute % 10) || Frame >= Rate.Dropped), Name + ", dropped frame number");
    }
    check(!TimeCode("00:01:00;01", 29).IsValid(), "invalid, dropped frame number, string");
    for (const char* Value : { "", "a", "garbage", "00:00:00:", "00:00:00:0", "00:00:00:00:00", "0:00:00:00", "00:00:0a:00", "00:00:00.", "1.s", "12a34f", "oops", "s", "ms", "h", "f", "t", "12x4s", "1 s", "1x.5s", "1.5xs", "--1s", "-", "-s" })
        check(!TimeCode(Value, 24).IsValid(), std::string("invalid, \"") + Value + '"');
    check(!TimeCode().IsSet() && TimeCode().ToString().empty() && !TimeCode().ToFrames(), "default constructor");
}

//---------------------------------------------------------------------------
static void test_strings()
{
    static const struct { const char* Value; uint32_t FramesMax; const char* Expected; int64_t Milliseconds; } Values[] =
    {
        { "01:02:03:04",            24, "01:02:03:04",            3723160 },
        { "01:02:03",               24, "01:02:03",               3723000 },
        { "00:00:01:060",          119, "00:00:01:060",              1500 },
        { "-00:00:01:12",           23, "-00:00:01:12",             -1500 },
        { "00:00:01.5",              0, "00:00:01.5",                1500 },
        { "00:00:01,500",            0, "00:00:01.500",              1500 },
        { "00:00:01.123456789",      0, "00:00:01.123456789",        1123 },
        { "00:00:01.1234567891",     0, "00:00:01.123456789",        1123 },
        { "00:00:01.12S25",          0, "00:00:01.12S25",            1480 },
        { "00:00:01.24000S48000",    0, "00:00:01.24000S48000",      1500 },
        { "2.5h",                    0, "02:30:00",               9000000 },
        { "90.0m",                   0, "01:30:00",               5400000 },
        { "1.5s",                    0, "00:00:01.5",                1500 },
        { "3661s",                   0, "01:01:01",               3661000 },
        { "1500ms",                  0, "00:00:01.500",              1500 },
        { "2h",                      0, "02:00:00",               7200000 },
        { "90m",                     0, "01:30:00",               5400000 },
        { "-1.5s",                   0, "-00:00:01.5",              -1500 },
        { "-90m",                    0, "-01:30:00",             -5400000 },
        { "36f",                    23, "00:00:01:12",               1500 },
        { "-36f",                   23, "-00:00:01:12",             -1500 },
        { "36t",                    23, "00:00:01.12S24",            1500 },
    };
    for (const auto& Value : Values)
    {
        const TimeCode TC(Value.Value, Value.FramesMax);
        check(TC.ToString(), Value.Expected, std::string("string, ") + Value.Value);
        check(TC.ToMilliseconds(), Value.Milliseconds, std::string("milliseconds, ") + Value.Value);
    }

    // Nothing is kept from the previous value
    for (const char* Previous : { "01:02:03:04", "-01:02:03:04", "--:--:--:--" })
        for (const char* Value : { "2h", "90m", "5s", "36f", "00:00:01:12" })
        {
            TimeCode Reused(Previous, 24);
            Reused.FromString(Value);
            check(Reused.ToString(), TimeCode(Value, 24).ToString(), std::string("string, previous value, ") + Previous + ", " + Value);
        }
    TimeCode Undefined0("--:--:--:--", 24);
    Undefined0.FromFrames((int64_t)25);
    check(Undefined0.ToString(), "00:00:01:00", "from frames, undefined previous value");
    check(TimeCode("1800f", 29, TimeCode::DropFrame().FPS1001()).ToString(), "00:01:00;02", "string, frame count, drop frame");
    check(TimeCode("1800f", 29).ToString(), "00:01:00:00", "string, frame count, non drop frame");

    const TimeCode DropFrame("00:01:00;02", 29);
    check(DropFrame.IsDropFrame() && DropFrame.Is1001fps(), "string, drop frame, flags");
    const TimeCode DropFrame30("00:01:00;02", 29, {}, true);
    check(DropFrame30.IsDropFrame() && !DropFrame30.Is1001fps(), "string, drop frame without 1.001, flags");

    const TimeCode Undefined("--:--:--:--", 24);
    check(Undefined.IsValid() && Undefined.IsUndefined() && !Undefined.IsSet(), "undefined, flags");
    check(Undefined.ToString(), "--:--:--:--", "undefined");
    check(TimeCode("--:--:--;--", 29, TimeCode::DropFrame()).ToString(), "--:--:--;--", "undefined, drop frame");

    TimeCode Field("00:00:01:00", 49);
    Field.SetField();
    ++Field;
    check(Field.ToString(), "00:00:01:00.1", "field");
}

//---------------------------------------------------------------------------
static void test_arithmetic()
{
    // Values around 0
    TimeCode TC("00:00:00:01", 24);
    static const char* const Values[] = { "00:00:00:01", "00:00:00:00", "-00:00:00:01", "-00:00:00:02" };
    for (int i = 0; i < 4; i++)
    {
        check(TC.ToString(), Values[i], "decrement around 0");
        check(TC.ToFrames(), 1 - i, "decrement around 0, frames");
        if (i < 3)
            --TC;
    }
    for (int i = 3; i >= 0; i--)
    {
        check(TC.ToString(), Values[i], "increment around 0");
        ++TC;
    }
    TimeCode Wrapped(0, 0, 0, 0, 24, TimeCode::Wrapped24Hours());
    --Wrapped;
    check(Wrapped.ToString(), "23:59:59:24", "decrement of 0, wrapped");

    TimeCode OneFps("00:00:00", 24);
    --OneFps;
    check(OneFps.ToString(), "-00:00:01", "decrement of 0, without frames");
    TimeCode Fields("00:01:00;02", 29);
    Fields.SetField();
    --Fields;
    check(Fields.ToString(), "00:00:59;14.1", "decrement, drop frame, field");

    // Prefix and postfix
    TC = TimeCode("00:00:01:00", 24);
    check((TC++).ToString(), "00:00:01:00", "postfix increment, returned value");
    check(TC.ToString(), "00:00:01:01", "postfix increment");
    check((TC--).ToString(), "00:00:01:01", "postfix decrement, returned value");
    check(TC.ToString(), "00:00:01:00", "postfix decrement");
    check((++TC).ToString(), "00:00:01:01", "prefix increment, returned value");
    check((--TC).ToString(), "00:00:01:00", "prefix decrement, returned value");

    // Negative seconds
    for (const rate& Rate : Rates)
        for (int64_t Frame = -40000; Frame < 0; Frame += 7)
        {
            const TimeCode FromFrames(Frame, Rate.FramesMax(), Rate.Flags());
            check(TimeCode(FromFrames.ToSeconds(), Rate.FramesMax(), Rate.Flags()).ToFrames(), Frame, "negative seconds, " + Rate.Name() + ", nearest");
            check(TimeCode(FromFrames.ToSeconds(), Rate.FramesMax(), Rate.Flags(), true).ToFrames(), Frame, "negative seconds, " + Rate.Name() + ", truncated");
        }
    // Position of a time, before and after 0
    for (const rate& Rate : Rates)
        for (int64_t Frame = -40000; Frame <= 40000; Frame += 7)
        {
            const std::string Name = "rounding of seconds, " + Rate.Name() + ", " + std::to_string(Frame);
            const double Begin = TimeCode(Frame, Rate.FramesMax(), Rate.Flags()).ToSeconds();
            const double Duration = (Rate.Is1001 ? 1.001 : 1.0) / Rate.FrameRate;
            check(TimeCode(Begin, Rate.FramesMax(), Rate.Flags(), TimeCode::Nearest).ToFrames(), Frame, Name + ", exact, nearest");
            check(TimeCode(Begin, Rate.FramesMax(), Rate.Flags(), TimeCode::Floor).ToFrames(), Frame, Name + ", exact, floor");
            check(TimeCode(Begin, Rate.FramesMax(), Rate.Flags(), TimeCode::Ceil).ToFrames(), Frame, Name + ", exact, ceil");
            for (double Part : { 0.01, 0.49, 0.51, 0.99 })
            {
                const double Seconds = Begin + Part * Duration;
                check(TimeCode(Seconds, Rate.FramesMax(), Rate.Flags(), TimeCode::Nearest).ToFrames(), Frame + (Part > 0.5), Name + ", nearest");
                check(TimeCode(Seconds, Rate.FramesMax(), Rate.Flags(), TimeCode::Floor).ToFrames(), Frame, Name + ", floor");
                check(TimeCode(Seconds, Rate.FramesMax(), Rate.Flags(), TimeCode::Ceil).ToFrames(), Frame + 1, Name + ", ceil");
                check(TimeCode(Seconds, Rate.FramesMax(), Rate.Flags(), true).ToFrames(), Frame + (Frame < 0), Name + ", truncated");
            }
        }
    static const struct { double Seconds; int64_t Nearest, Floor, Ceil, Truncate; } Documented[] = { { -0.03, -1, -1, 0, 0 }, { -0.01, 0, -1, 0, 0 }, { 0.01, 0, 0, 1, 0 }, { 0.03, 1, 0, 1, 0 } };
    for (const auto& Value : Documented)
    {
        check(TimeCode(Value.Seconds, 24).ToFrames(), Value.Nearest, "documented rounding, nearest");
        check(TimeCode(Value.Seconds, 24, TimeCode::flags(), TimeCode::Floor).ToFrames(), Value.Floor, "documented rounding, floor");
        check(TimeCode(Value.Seconds, 24, TimeCode::flags(), TimeCode::Ceil).ToFrames(), Value.Ceil, "documented rounding, ceil");
        check(TimeCode(Value.Seconds, 24, TimeCode::flags(), true).ToFrames(), Value.Truncate, "documented rounding, truncated");
    }
    // Sum with a frame count, compared to the conversion of the frame count
    for (const rate& Rate : Rates)
        for (int64_t Frame = -4000; Frame <= 200000; Frame += 61)
            for (int64_t Count : { 0, 1, -1, 2, -2, 5, -5, 29, -29, 100, -100, 1799, -1799, 5000, -5000 })
            {
                TimeCode Sum(Frame, Rate.FramesMax(), Rate.Flags());
                Sum += Count;
                check(Sum.ToString(), TimeCode(Frame + Count, Rate.FramesMax(), Rate.Flags()).ToString(), "sum with a frame count, " + Rate.Name());
                Sum -= Count;
                check(Sum.ToFrames(), Frame, "difference with a frame count, " + Rate.Name());
            }
    check((TimeCode("23:59:59:24", 24, TimeCode::Wrapped24Hours()) + (int64_t)1).ToString(), "00:00:00:00", "sum with a frame count, wrap");

    // Each byte value at each position
    for (size_t Pos = 0; Pos < 11; Pos++)
        for (int Byte = 0; Byte < 256; Byte++)
        {
            std::string Value = "01:02:03:04";
            Value[Pos] = (char)Byte;
            const bool IsSeparator = Pos % 3 == 2;
            const int Max = Pos == 3 || Pos == 6 ? '5' : Pos == 9 ? '2' : '9';
            const bool Expected = IsSeparator ? (Byte == ':' || (Pos == 8 && (Byte == ';' || Byte == '.' || Byte == ','))) : (Byte >= '0' && Byte <= Max);
            check(TimeCode(Value, 29).IsValid(), Expected, "byte value " + std::to_string(Byte) + " at position " + std::to_string(Pos));
        }

    // Formatting limits
    check(TimeCode(4294967295u, 59, 59, 4294967294u, 4294967294u, TimeCode::Negative().Timed()).ToString(), "-4294967295:59:59.4294967294S4294967295", "longest string");
    check(TimeCode(123, 4, 5, 6, 119).ToString(), "123:04:05:006", "3 digits for hours and frames");
    check(TimeCode((int64_t)3600, 0, TimeCode::DropFrame()).ToFrames(), (int64_t)3600, "drop frame without frames");
    check(TimeCode(-0.01f, 24, TimeCode::flags(), TimeCode::Floor).ToString(), "-00:00:00:01", "rounding of seconds, float");
    check(!TimeCode(1e300, 24).IsValid() && !TimeCode(-1e300, 24).IsValid() && !TimeCode(std::nan(""), 24).IsValid(), "seconds out of range");
    check(!TimeCode(-0.01, 24).IsNegative(), "negative seconds, rounded to 0");

    // Nominal time: seconds of the fields, without 1.001 and dropped frame numbers
    for (const rate& Rate : Rates)
        for (int64_t Frame = 0; Frame < 40000; Frame += 7)
        {
            const TimeCode FromFrames(Frame, Rate.FramesMax(), Rate.Flags());
            if (Rate.Dropped)
                check(TimeCode(FromFrames.ToSeconds(true), Rate.FramesMax(), Rate.Flags(), false, true).ToString(), FromFrames.ToString(), "nominal seconds, " + Rate.Name());
        }
    check(TimeCode(60.0, 29, TimeCode::DropFrame().FPS1001(), false, true).ToString(), "00:01:00;02", "nominal seconds, dropped frame number");
    check(TimeCode(60.0, 29, TimeCode::DropFrame().FPS1001(), TimeCode::Ceil, true).ToString(), "00:01:00;02", "nominal seconds, dropped frame number, ceil");
    check(TimeCode(60.0, 29, TimeCode::DropFrame().FPS1001(), TimeCode::Floor, true).ToString(), "00:00:59;29", "nominal seconds, dropped frame number, floor");
    check(TimeCode(-60.0, 29, TimeCode::DropFrame().FPS1001(), TimeCode::Floor, true).ToString(), "-00:01:00;02", "nominal seconds, dropped frame number, negative, floor");

    // Milliseconds and seconds
    for (const rate& Rate : Rates)
    {
        const TimeCode TC1(1, 0, 0, 0, Rate.FramesMax(), Rate.Flags());
        check(TC1.ToMilliseconds(), (int64_t)(TC1.ToSeconds() * 1000 + 0.5), "milliseconds and seconds, " + Rate.Name());
    }

    // Same frame rate
    for (int64_t A = -2000; A <= 2000; A += 37)
        for (int64_t B = -2000; B <= 2000; B += 41)
        {
            const TimeCode TC1(A, 29, TimeCode::DropFrame().FPS1001());
            const TimeCode TC2(B, 29, TimeCode::DropFrame().FPS1001());
            check((TC1 + TC2).ToFrames(), A + B, "sum");
            check((TC1 - TC2).ToFrames(), A - B, "difference");
            check((TC1 + B).ToFrames(), A + B, "sum with frames");
            check((TC1 - B).ToFrames(), A - B, "difference with frames");
        }

    // Different frame rates: no loss
    for (const rate& Rate1 : Rates)
        for (const rate& Rate2 : Rates)
        {
            const TimeCode TC1((int64_t)100003, Rate1.FramesMax(), Rate1.Flags());
            const TimeCode TC2((int64_t)50021, Rate2.FramesMax(), Rate2.Flags());
            const double Sum = (TC1 + TC2).ToSeconds() - (TC1.ToSeconds() + TC2.ToSeconds());
            const double Difference = (TC1 - TC2).ToSeconds() - (TC1.ToSeconds() - TC2.ToSeconds());
            check(Sum < 0.000001 && Sum > -0.000001, "sum, " + Rate1.Name() + " and " + Rate2.Name());
            check(Difference < 0.000001 && Difference > -0.000001, "difference, " + Rate1.Name() + " and " + Rate2.Name());
        }

    // Unset values
    const TimeCode Set("00:00:01:00", 24);
    check((TimeCode() + Set).ToString(), "00:00:01:00", "sum, unset first value");
    check((Set + TimeCode()).ToString(), "00:00:01:00", "sum, unset second value");
    check((TimeCode() - Set).ToString(), "-00:00:01:00", "difference, unset first value");

    // Rescale
    const TimeCode Rescaled("00:00:10:12", 24); // 10.48 seconds, 314.4 frames at 30 fps
    check(Rescaled.ToRescaled(29).ToString(), "00:00:10:14", "rescale, nearest");
    check(Rescaled.ToRescaled(29, {}, TimeCode::Floor).ToString(), "00:00:10:14", "rescale, floor");
    check(Rescaled.ToRescaled(29, {}, TimeCode::Ceil).ToString(), "00:00:10:15", "rescale, ceil");
    check(!TimeCode().ToRescaled(24).IsValid(), "rescale, unset value");
    check(TimeCode("--:--:--:--", 24).ToRescaled(29, TimeCode::DropFrame()).ToString(), "--:--:--;--", "rescale, undefined value");

    // -4 to 4 frames at 60 fps are -2 to 2 frames at 30 fps: half away from 0, toward -infinity, toward +infinity
    static const int64_t Halves[][3] = { { -2, -2, -2 }, { -2, -2, -1 }, { -1, -1, -1 }, { -1, -1, 0 }, { 0, 0, 0 }, { 1, 0, 1 }, { 1, 1, 1 }, { 2, 1, 2 }, { 2, 2, 2 } };
    for (int64_t Frame = -4; Frame <= 4; Frame++)
    {
        const TimeCode TC60(Frame, 59);
        check(TC60.ToRescaled(29).ToFrames(), Halves[Frame + 4][0], "rescale of " + std::to_string(Frame) + ", nearest");
        check(TC60.ToRescaled(29, {}, TimeCode::Floor).ToFrames(), Halves[Frame + 4][1], "rescale of " + std::to_string(Frame) + ", floor");
        check(TC60.ToRescaled(29, {}, TimeCode::Ceil).ToFrames(), Halves[Frame + 4][2], "rescale of " + std::to_string(Frame) + ", ceil");
    }
    check(TimeCode((int64_t)-24000, 23, TimeCode::FPS1001()).ToRescaled(23).ToFrames(), -24024, "rescale, negative, 23.976 to 24");
    check(TimeCode("01:00:00;00", 29).ToRescaled(29, TimeCode::FPS1001()).ToString(), "00:59:56:12", "rescale, drop frame to non drop frame");
    check(TimeCode((int64_t)24000, 23, TimeCode::FPS1001()).ToRescaled(23).ToFrames(), 24024, "rescale, 23.976 to 24");
}

//---------------------------------------------------------------------------
static void test_comparisons()
{
    static const char* const Values[] = { "", "-01:02:03:05", "-01:02:03:04", "-00:00:00:01", "00:00:00:00", "00:00:00:01", "00:02:03:04", "01:01:03:04", "01:02:02:04", "01:02:03:03", "01:02:03:04", "01:02:03:05", "01:02:04:04", "01:03:03:04", "02:02:03:04" };
    const int Size = sizeof(Values) / sizeof(*Values);
    for (int i = 0; i < Size; i++)
        for (int j = 0; j < Size; j++)
        {
            const TimeCode A(Values[i], 23), B(Values[j], 23);
            const std::string Name = std::string("comparison, ") + Values[i] + " and " + Values[j];
            check((A == B) == (i == j) && (A != B) == (i != j), Name + ", equality");
            check((A < B) == (i < j) && (A <= B) == (i <= j), Name + ", less");
            check((A > B) == (i > j) && (A >= B) == (i >= j), Name + ", greater");
        }
    const TimeCode Half24("00:00:01:12", 23), Half30("00:00:01:15", 29), More30("00:00:01:16", 29);
    check(Half24 == Half30 && Half24 <= Half30 && Half24 >= Half30, "comparison, same time with different frame rates");
    const TimeCode Negative24("-00:00:01:12", 23), Negative30("-00:00:01:15", 29);
    check(Negative24 == Negative30 && Negative24 != Half24 && Negative24 > TimeCode("-00:00:01:16", 29), "comparison, negative, different frame rates");
    check(TimeCode("-00:00:00:00", 24) == TimeCode("00:00:00:00", 24), "comparison, 0 and -0");
    check(TimeCode() == TimeCode("--:--:--:--", 24), "comparison, unset values");
    check(TimeCode("00:00:00.999999999") > TimeCode("00:00:00.99999999") && TimeCode("00:00:00.500000000") == TimeCode("00:00:00.5"), "comparison, high frame rates");
    check(Half24 < More30 && More30 > Half24 && Half24 != More30, "comparison, different frame rates");
}

//---------------------------------------------------------------------------
int main()
{
    const bool Full = std::getenv("TIMECODE_FULL_TEST") != nullptr;
    for (const rate& Rate : Rates)
        test_each_frame(Rate, Full);
    test_invalid();
    test_strings();
    test_arithmetic();
    test_comparisons();

    std::printf("%d checks, %d failed\n", Count, Failed);
    return Failed ? 1 : 0;
}
