CXX = g++
CXXFLAGS = -Wall -Wextra -pedantic -std=c++17

steb: main.cpp RawMode.cpp RawMode.h
	$(CXX) $(CXXFLAGS) main.cpp RawMode.cpp -o steb
	./steb

