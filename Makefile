#---------------------------------------------------------------------
# Makefile for VanitySearch
#
# Author : Jean-Luc PONS

SRC = Base58.cpp IntGroup.cpp main.cpp Random.cpp \
      Timer.cpp Int.cpp IntMod.cpp Point.cpp SECP256K1.cpp \
      Vanity.cpp GPU/GPUGenerate.cpp hash/ripemd160.cpp \
      hash/sha256.cpp hash/sha512.cpp hash/ripemd160_sse.cpp \
      hash/sha256_sse.cpp Bech32.cpp Wildcard.cpp

OBJDIR = obj

CORE_OBJET = $(addprefix $(OBJDIR)/, \
        Base58.o IntGroup.o Random.o Timer.o Int.o \
        IntMod.o Point.o SECP256K1.o Vanity.o GPU/GPUGenerate.o \
        hash/ripemd160.o hash/sha256.o hash/sha512.o \
        hash/ripemd160_sse.o hash/sha256_sse.o Bech32.o Wildcard.o)

ifdef gpu

CORE_OBJET += $(OBJDIR)/GPU/GPUEngine.o

endif

OBJET = $(CORE_OBJET) $(OBJDIR)/main.o

GUI_OBJET = $(addprefix $(OBJDIR)/gui/, \
        VanityApp.o MainFrame.o ToolsDialog.o)

WX_CONFIG  ?= wx-config
WX_CXXFLAGS = $(shell $(WX_CONFIG) --cxxflags)
WX_LIBS     = $(shell $(WX_CONFIG) --libs core,base)

CXX        = g++
CUDA       ?= $(HOME)/cuda-12.6
CXXCUDA    ?= g++
NVCC       = $(CUDA)/bin/nvcc
# nvcc requires joint notation w/o dot, i.e. "5.2" -> "52"
ccap       = $(shell echo $(CCAP) | tr -d '.')

ifdef gpu
ifdef debug
CXXFLAGS   = -DWITHGPU -m64  -mssse3 -Wno-write-strings -include cstdint -fno-strict-aliasing -g -I. -I$(CUDA)/include
else
CXXFLAGS   =  -DWITHGPU -m64 -mssse3 -Wno-write-strings -include cstdint -fno-strict-aliasing -O2 -I. -I$(CUDA)/include
endif
LFLAGS     = -lpthread -L$(CUDA)/lib64 -Wl,-rpath,$(CUDA)/lib64 -lcudart
else
ifdef debug
CXXFLAGS   = -m64 -mssse3 -Wno-write-strings -include cstdint -fno-strict-aliasing -g -I. -I$(CUDA)/include
else
CXXFLAGS   =  -m64 -mssse3 -Wno-write-strings -include cstdint -fno-strict-aliasing -O2 -I. -I$(CUDA)/include
endif
LFLAGS     = -lpthread
endif


#--------------------------------------------------------------------

ifdef gpu
ifdef debug
$(OBJDIR)/GPU/GPUEngine.o: GPU/GPUEngine.cu
	$(NVCC) -allow-unsupported-compiler -G -maxrregcount=0 --ptxas-options=-v --compile --compiler-options -fPIC -ccbin $(CXXCUDA) -m64 -g -I$(CUDA)/include -gencode=arch=compute_$(ccap),code=sm_$(ccap) -o $(OBJDIR)/GPU/GPUEngine.o -c GPU/GPUEngine.cu
else
$(OBJDIR)/GPU/GPUEngine.o: GPU/GPUEngine.cu
	$(NVCC) -allow-unsupported-compiler -maxrregcount=0 --ptxas-options=-v --compile --compiler-options -fPIC -ccbin $(CXXCUDA) -m64 -O2 -I$(CUDA)/include -gencode=arch=compute_$(ccap),code=sm_$(ccap) -o $(OBJDIR)/GPU/GPUEngine.o -c GPU/GPUEngine.cu
endif
endif

$(OBJDIR)/%.o : %.cpp
	$(CXX) $(CXXFLAGS) -o $@ -c $<

$(OBJDIR)/gui/%.o : gui/%.cpp
	$(CXX) $(CXXFLAGS) $(WX_CXXFLAGS) -o $@ -c $<

all: VanitySearch

gui: VanitySearchGUI

VanitySearch: $(OBJET)
	@echo Making VanitySearch...
	$(CXX) $(OBJET) $(LFLAGS) -o VanitySearch

VanitySearchGUI: $(CORE_OBJET) $(GUI_OBJET)
	@echo Making VanitySearchGUI...
	$(CXX) $(CORE_OBJET) $(GUI_OBJET) $(LFLAGS) $(WX_LIBS) -o VanitySearchGUI

$(OBJET): | $(OBJDIR) $(OBJDIR)/GPU $(OBJDIR)/hash
$(CORE_OBJET): | $(OBJDIR) $(OBJDIR)/GPU $(OBJDIR)/hash
$(GUI_OBJET): | $(OBJDIR)/gui

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(OBJDIR)/GPU: $(OBJDIR)
	cd $(OBJDIR) &&	mkdir -p GPU

$(OBJDIR)/hash: $(OBJDIR)
	cd $(OBJDIR) &&	mkdir -p hash

$(OBJDIR)/gui: $(OBJDIR)
	mkdir -p $(OBJDIR)/gui

clean:
	@echo Cleaning...
	@rm -f obj/*.o
	@rm -f obj/GPU/*.o
	@rm -f obj/hash/*.o
	@rm -f obj/gui/*.o

