#using the proper command to compile everything
CPP = g++ -std=c++17 -pedantic-errors -Wall -Wextra
CPPWIN = x86_64-w64-mingw32-g++ --static -std=c++17 -pedantic-errors -Wall -Wextra


CC = gcc -std=c99 -pedantic-errors -Wall -Wextra
CCWIN = x86_64-w64-mingw32-gcc --static -std=c99 -pedantic-errors -Wall -Wextra

#hard Drive
HDD = /run/media/dimanari/HDD/

# all the flags we can ever want
CFLAGS = -I code
CFLAGSWIN = -I code

# valgrind used to be a nice tool for memory leak detection but is no longer updated
vlg = valgrind --leak-check=yes --track-origins=yes

# release and debug flags so we can debug our code and optimize it at will
RELEASE = -DNDEBUG -O3
DEBUG = -D_DEBUG -g

# included libraries
libs = 
libs_win = 

# header libraries are a shared dependancy

BUILD_DIR := out
SOURCEDIR := code
header_files := $(shell find $(SOURCEDIR) -name '*.hpp') $(shell find $(SOURCEDIR) -name '*.h')

SRCS := $(shell find $(SOURCEDIR) -name '*.cpp')
SRCCS := $(shell find $(SOURCEDIR) -name '*.c')

OBJS := $(addprefix $(BUILD_DIR)/,$(patsubst $(SOURCEDIR)/%.cpp,%.o,$(SRCS)))
OBJC := $(addprefix $(BUILD_DIR)/,$(patsubst $(SOURCEDIR)/%.c,%_c.o,$(SRCCS)))
# generate paths for all game objects
game_obj = $(OBJS) $(OBJC) #$(patsubst code/%.cpp,out/%.o,$(wildcard code/*/*.cpp))

# actual game object paths
objects = $(game_obj)
objects_debug = $(objects:.o=_d.o)
objects_win = $(objects:.o=_win.o)

# all of our final files
all : release debug windows

# names of executables
debug : game_d.out
release : game_r.out
windows : game.exe

# how to compile object files
$(BUILD_DIR)/%_c.o : $(SOURCEDIR)/%.c $(header_files)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(RELEASE) -c -o $@ $<

$(BUILD_DIR)/%_c_d.o : $(SOURCEDIR)/%.c $(header_files)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) $(DEBUG) -c -o $@ $<

$(BUILD_DIR)/%_c_win.o : $(SOURCEDIR)/%.c $(header_files)
	mkdir -p $(@D)
	$(CCWIN) $(CFLAGSWIN) $(RELEASE) -c -o $@ $<

# how to compile object files
$(BUILD_DIR)/%.o : $(SOURCEDIR)/%.cpp $(header_files)
	mkdir -p $(@D)
	$(CPP) $(CFLAGS) $(RELEASE) -c -o $@ $<

$(BUILD_DIR)/%_d.o : $(SOURCEDIR)/%.cpp $(header_files)
	mkdir -p $(@D)
	$(CPP) $(CFLAGS) $(DEBUG) -c -o $@ $<

$(BUILD_DIR)/%_win.o : $(SOURCEDIR)/%.cpp $(header_files)
	mkdir -p $(@D)
	$(CPPWIN) $(CFLAGSWIN) $(RELEASE) -c -o $@ $<

# how to compile output file
game_d.out : $(objects_debug)
	$(CC) $(CFLAGS) $(DEBUG) -o $@ $^ $(libs)

%_r.out : $(objects)
	$(CC) $(CFLAGS) $(RELEASE) -o $@ $^ $(libs)

%.exe : $(objects_win)
	$(CCWIN) $(CFLAGSWIN) $(RELEASE) -o $@ $^ $(libs_win)

# run our files through make
debug_r : game_d.out
	./$^

release_r : game_r.out
	./$^

release_win : game.exe
	wine ./$^

$$(@D):
	@mkdir -p $$@
#cleanup
.PHONY : clean
clean : 
	rm -f out/*/*.o out/*.o *.out *.exe
