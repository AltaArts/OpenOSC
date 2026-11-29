#pragma once
#include "ff.h"

namespace openosc {
// A FatFs file closed when it goes out of scope (unless close() did it first).
class OpenFile {
public:
    OpenFile() = default;
    OpenFile(const OpenFile &) = delete;
    OpenFile &operator=(const OpenFile &) = delete;
    ~OpenFile() { if (open_) f_close(&file_); }
    bool open(const char *path, BYTE mode) { open_ = f_open(&file_, path, mode) == FR_OK; return open_; }
    bool close() { open_ = false; return f_close(&file_) == FR_OK; }
    FIL &file() { return file_; }
private:
    FIL file_{};
    bool open_ = false;
};
} // namespace openosc
