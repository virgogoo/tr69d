TARGET := tr69d

SRCS := \
	main.cpp \
	Config.cpp \
	HttpClient.cpp \
	Soap.cpp \
	Cwmp.cpp \
	Datamodel.cpp \
	ConnectionRequestServer.cpp

OBJS := $(SRCS:.cpp=.o)

CXXFLAGS += -Wall -Wextra -O2
CXXFLAGS += -std=c++17
CXXFLAGS += -I.
CXXFLAGS += -pthread

LDLIBS += -lcurl -luci -pthread

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LDFLAGS) $(LDLIBS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJS)
