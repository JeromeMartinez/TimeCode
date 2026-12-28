// SPDX-License-Identifier: MIT
// Handling of all time codes and of unusual content by each library
#include "libraries.h"

int main()
{
    static const char* const Rate_Names[] = { "25 fps", "29.97 fps drop frame", "59.94 fps drop frame" };
    for (const library* const* Lib = Libraries; *Lib; Lib++)
    {
        const library& L = **Lib;
        printf("%s\n", L.Name);
        for (int r = 0; r < L.Rates; r++)
        {
            // Each frame of 24 hours
            const rate Rate = (rate)r;
            int64_t Frames = 0, Parse = 0, Format = 0, Increment = 0;
            std::string Example;
            for (counter Counter(Rate); Counter.H < 24; Counter.next(), Frames++)
            {
                const std::string Expected = Counter.str();
                if (L.Parse(Expected.c_str(), Rate) != Frames)
                    Parse++;
                const char* Result = L.Format(Frames, Rate);
                if (Expected != Result && !Format++)
                    Example = Expected + " is " + Result;
            }
            if (L.Increment)
                Increment = L.Increment(Frames - 1, Rate) - (Frames - 1);
            printf("  %s, %lld frames: %lld wrong when parsing, %lld when formatting %s, difference with increments %lld\n", Rate_Names[r],
                (long long)Frames, (long long)Parse, (long long)Format, Example.c_str(), (long long)Increment);
        }
        const struct { const char* Value; rate Rate; } Values[] =
        {
            { "00:01:00;00", FPS2997DF }, // Dropped
            { "00:00:00:25", FPS25 },     // Too high
            { "00:60:00:00", FPS25 },
            { "00:00:01", FPS25 },        // Incomplete
            { "00:00:01:00x", FPS25 },    // Trailing character
            { "abc", FPS25 },
            { "", FPS25 },
            { "24:00:00:00", FPS25 },
            { "-00:00:01:00", FPS25 },
        };
        for (const auto& Value : Values)
        {
            const int64_t Result = L.Parse(Value.Value, Value.Rate);
            if (Result == Invalid)
                printf("  '%s': error\n", Value.Value);
            else
                printf("  '%s': %lld frames, %s\n", Value.Value, (long long)Result, L.Format(Result, Value.Rate));
        }
        for (int64_t Frames : { (int64_t)-25, (int64_t)2160000, (int64_t)10000000000 })
            printf("  %lld frames: '%s'\n", (long long)Frames, L.Format(Frames, FPS25));
    }
}
