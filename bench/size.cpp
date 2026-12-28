// SPDX-License-Identifier: MIT
// Program using only one library, or none, for the measure of its size
#include "libraries.h"

int main(int argc, char* argv[])
{
    String = argv[0];
#if LIBRARY >= 0
    String = Libraries[0]->Offset(argv[argc - 1], (rate)(argc % 2));
#endif
    return (int)String.size() + Buffer[argc];
}
