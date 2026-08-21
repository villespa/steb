CXX = g++
CXXFLAGS = -Wall -Wextra -pedantic -std=c++17
SRCS = main.cpp RawMode.cpp Die.cpp Editor.cpp
HEADERS = RawMode.h Die.h Editor.h

steb: $(SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o steb

run: steb
	./steb

clean:
	rm -f steb

.PHONY: run clean
