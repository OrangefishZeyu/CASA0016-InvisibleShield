#define CIGARETTE_SKETCH_HOST_TEST
#include "print_stub.h"
#include "DeferredLog.h"
struct Sink {
  uint8_t data[2048];
  unsigned count = 0, calls = 0, largest = 0;
  bool refuse = false;
  size_t write(const uint8_t *bytes, size_t length) {
    ++calls;
    if (refuse) return size_t(-1);
    if (length > largest) largest = length;
    for (unsigned i=0; i<length; ++i) data[count++] = bytes[i];
    return length;
  }
};
#define EXPECT(x) do { if (!(x)) return __LINE__; } while (0)
extern "C" int deferredLogTest() {
  DeferredLog log;
  Sink sink;
  EXPECT(log.beginPacket(true));
  for (unsigned i=0; i<200; ++i) log.write(i);
  EXPECT(log.endPacket());
  for (unsigned i=0; i<1000; ++i) log.pump(sink,true,false);
  EXPECT(sink.calls == 0 && log.pending());
  EXPECT(!log.beginPacket(true) && log.dropped == 1);
  for (unsigned i=0; i<4; ++i) log.pump(sink,true,true);
  EXPECT(!log.pending() && sink.count == 200 && sink.largest == 63);
  for (unsigned i=0; i<200; ++i) EXPECT(sink.data[i] == uint8_t(i));
  EXPECT(log.beginPacket(true));
  for (unsigned i=0; i<1025; ++i) log.write('x');
  EXPECT(!log.endPacket() && !log.pending() && log.dropped == 2);
  EXPECT(log.beginPacket(true)); log.write('a'); EXPECT(log.endPacket());
  sink.refuse = true; log.pump(sink,true,true);
  EXPECT(log.pending() && sink.count == 200);
  sink.refuse = false; log.pump(sink,true,true);
  EXPECT(!log.pending() && sink.count == 201 && sink.data[200] == 'a');
  EXPECT(log.beginPacket(true)); log.write('b'); EXPECT(log.endPacket());
  log.pump(sink,false,false);
  EXPECT(!log.pending() && sink.count == 201);
  return 0;
}
