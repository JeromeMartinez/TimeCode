// SPDX-License-Identifier: MIT
// Speed, optionally compared to other libraries (BENCH_OTHERS)
// Usage: bench [file with the sizes, from size.sh]
#include "libraries.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <vector>

static const rate Rates[] = { FPS25, FPS2997DF };
static const char* const Rate_Names[] = { "25 fps", "29.97 fps drop frame" };
static const char* const Operations[] = { "Parse", "Format", "Parse, add, format", "Increment" };
static const int64_t Increments = 100000;

struct item { int64_t Frames; std::string Value, Value100; };

static volatile int64_t Sink;

// Return the count of operations, or -1 if a result is wrong (with Check)
static int64_t run(const library& Lib, int Operation, rate Rate, const std::vector<item>& Items, bool Check)
{
    bool Ok = true;
    int64_t Sum = 0;
    switch (Operation)
    {
        case 0: for (const item& Item : Items) { const int64_t Result = Lib.Parse(Item.Value.c_str(), Rate); Sum += Result; if (Check) Ok &= Result == Item.Frames; } break;
        case 1: for (const item& Item : Items) { const char* Result = Lib.Format(Item.Frames, Rate); Sum += Result[7]; if (Check) Ok &= Item.Value == Result; } break;
        case 2: for (const item& Item : Items) { const char* Result = Lib.Offset(Item.Value.c_str(), Rate); Sum += Result[7]; if (Check) Ok &= Item.Value100 == Result; } break;
        case 3: Sum = Lib.Increment(Increments, Rate); if (Check) Ok &= Sum == Increments; break;
    }
    Sink = Sum;
    return !Ok ? -1 : Operation == 3 ? Increments : (int64_t)Items.size();
}

int main(int argc, char* argv[])
{
    std::vector<double> Sizes;
    if (argc > 1)
    {
        FILE* File = fopen(argv[1], "r");
        double Size;
        while (File && fscanf(File, "%lf", &Size) == 1)
            Sizes.push_back(Size);
        if (File)
            fclose(File);
    }

    for (size_t r = 0; r < 2; r++)
    {
        const rate Rate = Rates[r];
        // 10007 time codes spread over nearly 24 hours, in a random order
        const int64_t Step = Rate == FPS25 ? 215 : 258;
        std::vector<item> Items;
        std::vector<std::string> Values;
        counter Counter(Rate);
        for (int64_t i = 0; i < 10007 * Step + 100; i++, Counter.next())
        {
            if (i % Step == 0 && i / Step < 10007)
                Items.push_back({ i, Counter.str(), "" });
            if (i % Step == 100 % Step && i >= 100)
                Items[(size_t)((i - 100) / Step)].Value100 = Counter.str();
        }
        unsigned long long Random = 88172645463325252ULL; // xorshift64
        for (size_t i = Items.size() - 1; i; i--)
        {
            Random ^= Random << 13;
            Random ^= Random >> 7;
            Random ^= Random << 17;
            std::swap(Items[i], Items[Random % (i + 1)]);
        }

        printf("%s%s:\n\n| Library |", r ? "\n" : "", Rate_Names[r]);
        for (const char* Operation : Operations)
            printf(" %s |", Operation);
        printf("%s\n|---|---:|---:|---:|---:|%s\n", Sizes.empty() ? "" : " Extra size |", Sizes.empty() ? "" : "---:|");
        std::vector<std::vector<double>> Speeds(sizeof(Libraries) / sizeof(*Libraries), std::vector<double>(4));
        // Several rounds, so a temporary load of the machine does not penalize a library
        for (int Round = 0; Round < 5; Round++)
            for (size_t i = 0; Libraries[i]; i++)
                for (int Operation = 0; Operation < 4; Operation++)
                {
                    if (Operation == 3 && !Libraries[i]->Increment)
                        continue;
                    if (!Round && run(*Libraries[i], Operation, Rate, Items, true) < 0)
                        fprintf(stderr, "Wrong result: %s, %s, %s\n", Libraries[i]->Name, Rate_Names[r], Operations[Operation]);
                    double Total = 0;
                    while (Total < 0.05)
                    {
                        const auto Begin = std::chrono::steady_clock::now();
                        const int64_t Count = run(*Libraries[i], Operation, Rate, Items, false);
                        const double Time = std::chrono::duration<double>(std::chrono::steady_clock::now() - Begin).count();
                        Total += Time;
                        Speeds[i][Operation] = std::max(Speeds[i][Operation], (double)Count / 1e6 / Time);
                    }
                }
        // No decimal if all the values of the column are more than 10
        int Decimals[5] = {};
        for (size_t i = 0; Libraries[i]; i++)
        {
            for (int Operation = 0; Operation < 4; Operation++)
                if (Speeds[i][Operation] && Speeds[i][Operation] <= 10)
                    Decimals[Operation] = 1;
            if (i < Sizes.size() && Sizes[i] <= 10000)
                Decimals[4] = 1;
        }
        for (size_t i = 0; Libraries[i]; i++)
        {
            printf("| %s |", Libraries[i]->Name);
            for (int Operation = 0; Operation < 4; Operation++)
                Speeds[i][Operation] ? printf(" %.*f |", Decimals[Operation], Speeds[i][Operation]) : printf(" - |");
            if (i < Sizes.size())
                printf(" %.*f KB |", Decimals[4], Sizes[i] / 1000);
            printf("\n");
        }
    }
}
