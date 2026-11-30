// WriteWatch where write_watch.cpp does not build (it needs Linux x86-64: sigaction, SYS_mprotect, and it wraps read/pread/fread/mprotect).
// Start() says no, so the texture cache keeps hashing every texture every frame, as before the write watch.
#include "write_watch.h"

namespace gh2render {

bool WriteWatch::Start(uint8_t*) { return false; }
bool WriteWatch::Active() { return false; }
uint32_t WriteWatch::Epoch() { return 0; }
bool WriteWatch::Arm(uint32_t, uint64_t) { return false; }
bool WriteWatch::Written(uint32_t, uint64_t, uint32_t) { return true; }
WriteWatch::Stats WriteWatch::GetStats() { return {}; }

}  // namespace gh2render
