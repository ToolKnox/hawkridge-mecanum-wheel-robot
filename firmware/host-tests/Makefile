# Host unit tests for the mecanum firmware logic. Native g++, no board.
# make -C firmware/host-tests              (build output in ./build unless BUILD=<dir> is given)
BUILD ?= build
CXX ?= g++
CXXFLAGS ?= -std=c++11 -Wall -Wextra -Werror -O1 -I../mecanum

all: $(BUILD)/test_mecanum_logic
	$(BUILD)/test_mecanum_logic

$(BUILD)/test_mecanum_logic: test_mecanum_logic.cpp ../mecanum/mecanum_logic.h ../mecanum/config.h
	mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -o $@ test_mecanum_logic.cpp -lm

clean:
	rm -f $(BUILD)/test_mecanum_logic

.PHONY: all clean
