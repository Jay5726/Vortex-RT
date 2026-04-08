CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -O2 -g -Wno-deprecated-declarations
LDFLAGS = -pthread

all: demo benchmark dining

demo: demo.o vortex.o scheduler.o sync.o
	$(CXX) $(CXXFLAGS) -o demo demo.o vortex.o scheduler.o sync.o $(LDFLAGS)

benchmark: benchmark.o vortex.o scheduler.o sync.o
	$(CXX) $(CXXFLAGS) -o benchmark benchmark.o vortex.o scheduler.o sync.o $(LDFLAGS)

dining: dining.o vortex.o scheduler.o sync.o
	$(CXX) $(CXXFLAGS) -o dining dining.o vortex.o scheduler.o sync.o $(LDFLAGS)

demo.o: demo.cpp vortex.h
	$(CXX) $(CXXFLAGS) -c demo.cpp

benchmark.o: benchmark.cpp vortex.h
	$(CXX) $(CXXFLAGS) -c benchmark.cpp

dining.o: dining.cpp vortex.h
	$(CXX) $(CXXFLAGS) -c dining.cpp

vortex.o: vortex.cpp vortex.h vortex_internal.h
	$(CXX) $(CXXFLAGS) -c vortex.cpp

scheduler.o: scheduler.cpp vortex.h vortex_internal.h
	$(CXX) $(CXXFLAGS) -c scheduler.cpp

sync.o: sync.cpp vortex.h vortex_internal.h
	$(CXX) $(CXXFLAGS) -c sync.cpp

clean:
	rm -f *.o demo benchmark dining
