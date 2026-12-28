# SPDX-License-Identifier: MIT
# The library is only TimeCode.cpp and TimeCode.h, this file is for its tests and benchmark

CC       ?= cc
CXX      ?= c++
CFLAGS   ?= -O2
CXXFLAGS ?= -O2
WARNINGS  = -Wall -Wextra
SANITIZE  = -O2 -g -fsanitize=address,undefined -fno-sanitize-recover=all
SOURCES   = test/test.cpp TimeCode.cpp
B         = build
O         = $(B)/others
OTHERS    = -DBENCH_OTHERS -DOPENTIME_STATIC -I$(O)/tcutils/include -I$(O)/otio/src -I$(O)/libvtc/include -I$(O)/libtimecode/src -I$(O)/ffmpeg \
            $(O)/tcutils.a $(O)/otio.a $(O)/libvtc.a $(O)/libtimecode.a $(O)/ffmpeg/libavutil/libavutil.a -lm -pthread

export CC CXX CFLAGS CXXFLAGS

.PHONY: test test-sanitize bench bench-others clean

test: | $(B)
	$(CXX) -std=c++11 $(CXXFLAGS) $(WARNINGS) $(SOURCES) -o $(B)/test-cpp11
	$(CXX) -std=c++17 $(CXXFLAGS) $(WARNINGS) $(SOURCES) -o $(B)/test-cpp17
	$(B)/test-cpp11
	$(B)/test-cpp17

test-sanitize: | $(B)
	$(CXX) -std=c++11 $(SANITIZE) -DTIMECODE_QUICK_TEST $(SOURCES) -o $(B)/test-sanitize
	$(B)/test-sanitize

bench: | $(B)
	$(CXX) -std=c++17 $(CXXFLAGS) $(WARNINGS) bench/bench.cpp TimeCode.cpp -o $(B)/bench
	$(B)/bench

# Download, build and compare other libraries
bench-others: | $(B)
	sh bench/get-others.sh $(O)
	$(CXX) -std=c++17 $(CXXFLAGS) bench/bench.cpp TimeCode.cpp $(OTHERS) -o $(B)/bench-others
	$(CXX) -std=c++17 $(CXXFLAGS) bench/behavior.cpp TimeCode.cpp $(OTHERS) -o $(B)/behavior
	sh bench/size.sh $(O) $(OTHERS) > $(B)/sizes.txt
	$(B)/bench-others $(B)/sizes.txt
	$(B)/behavior

$(B):
	mkdir -p $(B)

clean:
	rm -rf $(B)
