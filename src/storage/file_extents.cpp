#include "openosc/storage/file_extents.hpp"

namespace openosc {
// Each cluster through FatFs's own seek, a byte into it: the walk ends with the file's size, so a FAT
// chain that loops or leaves the volume is refused and never followed further.
FileExtents::Result FileExtents::map(FIL& file) {
    clear();
    FATFS* fs = file.obj.fs;
    const uint32_t size = f_size(&file);
    if (!fs || !size || !fs->csize) return Result::Scattered;
    const auto refuse = [this](Result result) { clear(); return result; };
    const uint32_t cluster = uint32_t(fs->csize) * fs->ssize;
    const uint32_t clusters = (size - 1) / cluster + 1;
    for (uint32_t index = 0; index < clusters; ++index) {
        const FRESULT sought = f_lseek(&file, FSIZE_t(index) * cluster + 1);
        if (sought == FR_INT_ERR) return refuse(Result::Scattered); // A cluster outside the volume.
        if (sought != FR_OK) return refuse(Result::Unreadable);
        const DWORD at = file.clust;
        if (at < 2 || at >= fs->n_fatent) return refuse(Result::Scattered);
        const uint64_t address = (uint64_t(fs->database) + uint64_t(at - 2) * fs->csize) * fs->ssize;
        const uint32_t bytes = size - index * cluster < cluster ? size - index * cluster : cluster;
        if (address + bytes > 0xffffffffULL) return refuse(Result::Scattered);
        for (unsigned i = 0; i < runs_; ++i) // A cluster twice: the chain loops.
            if (address < uint64_t(run_[i].address) + run_[i].bytes && run_[i].address < address + bytes)
                return refuse(Result::Scattered);
        Run* last = runs_ ? &run_[runs_ - 1] : nullptr;
        if (last && uint64_t(last->address) + last->bytes == address) last->bytes += bytes;
        else if (runs_ == MaxRuns) return refuse(Result::Scattered);
        else run_[runs_++] = {uint32_t(address), bytes};
    }
    bytes_ = size;
    return f_lseek(&file, 0) == FR_OK ? Result::Mapped : refuse(Result::Unreadable);
}
bool FileExtents::locate(uint32_t offset, uint32_t& address, uint32_t& contiguous) const {
    uint32_t start = 0;
    for (unsigned i = 0; i < runs_; start += run_[i++].bytes)
        if (offset < start + run_[i].bytes) {
            address = run_[i].address + (offset - start);
            contiguous = run_[i].bytes - (offset - start);
            return true;
        }
    return false;
}
}
