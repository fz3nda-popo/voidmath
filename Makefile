CXX = aarch64-linux-gnu-g++
CXXFLAGS = -O3 -std=c++17 -march=armv8-a+crc+simd -Wall -Isrc
LDFLAGS = -lSDL2 -lpthread -lm

TARGET = Voidmath
SRCS = src/main.cpp src/dsp_engine.cpp
OBJS = $(SRCS:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(LDFLAGS)
	aarch64-linux-gnu-strip $(TARGET)

src/%.o: src/%.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
