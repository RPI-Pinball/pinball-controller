SRCDIR:=src
INCDIR:=include
OUTDIR:=build

OBJDIR:=$(OUTDIR)/obj

CXX:=g++
CFLAGS:=-I$(INCDIR) -Wall -Wextra -Werror -g -lm -lpthread \
		-DSK_GANESH -DSK_GL -DSK_RELEASE -DNDEBUG \
		$(GLFW_CFLAGS) $(GLFW_LIBS) \
		$(SKIA_CFLAGS) $(SKIA_LIBS)

ifdef DEF
USEDEF=-D $(DEF)
else
USEDEF=
endif

_DEPS=
DEPS=$(patsubst %,$(INCDIR)/%,$(_DEPS))

_USER_OBJ=main.o pinballwindow.o miniaudio.o
USER_OBJ=$(patsubst %,$(OBJDIR)/%,$(_USER_OBJ))

USER_EXE=pinball_controller

.PHONY: all setup user clean

all: setup user

setup:
	mkdir -p $(SRCDIR) $(OBJDIR) $(INCDIR) $(OUTDIR)

user: $(USER_EXE)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp $(DEPS)
	$(CXX) -c -o $@ $< $(CFLAGS) $(USEDEF)

$(USER_EXE): $(USER_OBJ)
	$(CXX) -o $(OUTDIR)/$@ $^ $(CFLAGS) $(USEDEF)

clean:
	rm -f $(OBJDIR)/*.o *~ core $(SRCDIR)/*~ $(INCDIR)/*~ $(OUTDIR)/$(USER_EXE)
