// SPDX-License-Identifier: Apache-2.0
// Copyright 2024-2026, Amlal El Mahrouss (amlal@nekernel.org)
// Licensed under the Apache License, Version 2.0 (see LICENSE file)
// Official repository: https://github.com/ne-app-eu/krnl

/// @file DiskImage+OpenHeFSKernel.cc
/// @brief Kernel side of the OpenHeFS image writer: runs the kernel's own OpenHeFS format and
/// checker, with the kernel services they use (heap, terminal, runtime checks, main drive) mapped
/// onto the DI_HEFS_IO the System side provides.

#include "DiskImage+OpenHeFS.h"
#include "KernelKit/KPC.h"

#include <FSKit/OpenHeFS.h>
#include <KernelKit/DebugOutput.h>
#include <KernelKit/HeapMgr.h>
#include <src/FS/OpenHeFS+Detail.h>

namespace Details {
const DI::OpenHeFS::DI_HEFS_IO* sIOCtx = nullptr;

Ne::Kernel::Void di_io(Ne::Kernel::DriveTrait::DrivePacket& packet, bool write) {
  packet.fPacketGood = false;
  if (!sIOCtx || sIOCtx->f_Sector == 0) return;

  const unsigned long long at = packet.fPacketLba * sIOCtx->f_Sector;

  if (packet.fPacketSize % sIOCtx->f_Sector != kErrorSuccess || at > sIOCtx->f_Size ||
      packet.fPacketSize > sIOCtx->f_Size - at)
    return;

  packet.fPacketGood =
      write ? sIOCtx->f_Write(sIOCtx->f_Ctx, at, packet.fPacketContent, packet.fPacketSize)
            : sIOCtx->f_Read(sIOCtx->f_Ctx, at, packet.fPacketContent, packet.fPacketSize);
}

Ne::Kernel::Void di_input_internal(Ne::Kernel::DriveTrait::DrivePacket& packet) {
  di_io(packet, false);
}

Ne::Kernel::Void di_output_internal(Ne::Kernel::DriveTrait::DrivePacket& packet) {
  di_io(packet, true);
}
} // namespace Details

namespace Ne::Kernel {
VoidPtr mm_alloc_ptr(SizeT sz, Bool, Bool, SizeT) {
  if (!Details::sIOCtx || sz == 0) return nullptr;

  VoidPtr ptr = Details::sIOCtx->f_Alloc(sz);
  if (ptr) rt_set_memory(ptr, 0, sz);

  return ptr;
}

Int32 mm_free_ptr(VoidPtr ptr) {
  if (Details::sIOCtx && ptr) Details::sIOCtx->f_Release(ptr);
  return 0;
}

TerminalDevice::~TerminalDevice() = default;

TerminalDevice TerminalDevice::The() {
  return TerminalDevice([](IDevice<const Char*>*, const Char*) {},
                        [](IDevice<const Char*>*, const Char*) {});
}

void ke_runtime_check(bool expr, const Char* file, const Char* line) {
  NE_UNUSED(file);
  NE_UNUSED(line);

  if (!expr && Details::sIOCtx) Details::sIOCtx->f_Fatal("OpenHeFS: runtime check failed");
}

void ke_stop_runtime(const Int32& id, const Char* message) {
  NE_UNUSED(id);
  if (Details::sIOCtx) Details::sIOCtx->f_Fatal(message ? message : "OpenHeFS: kernel stop");
}

Void io_construct_main_drive(DriveTrait& trait) {
  trait = DriveTrait{};
  if (!Details::sIOCtx) return;

  trait.fInput    = Details::di_input_internal;
  trait.fOutput   = Details::di_output_internal;
  trait.fSectorSz = Details::sIOCtx->f_Sector;
  trait.fLbaStart = Details::sIOCtx->f_PartLba;
  trait.fLbaEnd   = Details::sIOCtx->f_Size / Details::sIOCtx->f_Sector;
  trait.fKind     = kMassStorageDrive;
}
} // namespace Ne::Kernel

/// @brief The kernel sources use new/delete (AsciiUtils); route them to the image's allocator
/// instead of pulling libstdc++ into the DLL.
VoidPtr operator new(__SIZE_TYPE__ sz) {
  return Ne::Kernel::mm_alloc_ptr(sz, true, false, 0);
}

VoidPtr operator new[](__SIZE_TYPE__ sz) {
  return Ne::Kernel::mm_alloc_ptr(sz, true, false, 0);
}

void operator delete(VoidPtr ptr) noexcept {
  Ne::Kernel::mm_free_ptr(ptr);
}

void operator delete[](VoidPtr ptr) noexcept {
  Ne::Kernel::mm_free_ptr(ptr);
}

void operator delete(VoidPtr ptr, __SIZE_TYPE__) noexcept {
  Ne::Kernel::mm_free_ptr(ptr);
}

void operator delete[](VoidPtr ptr, __SIZE_TYPE__) noexcept {
  Ne::Kernel::mm_free_ptr(ptr);
}

Ne::Kernel::SizeT drv_std_get_size() {
  return Details::sIOCtx ? Details::sIOCtx->f_Size : 0;
}

Ne::Kernel::SizeT drv_std_get_sector_count() {
  return Details::sIOCtx && Details::sIOCtx->f_Sector ? 
    Details::sIOCtx->f_Size / Details::sIOCtx->f_Sector : 0;
}

IMPORT_C SInt64 DI::OpenHeFS::di_hefs_format(const DI_HEFS_IO& io, const char8_t* label) {
  using namespace Ne::Kernel;

  if (!io.f_Read || !io.f_Write || !io.f_Alloc || !io.f_Release || !io.f_Fatal ||
      io.f_Sector == 0 || io.f_PartLba * io.f_Sector >= io.f_Size || !label)
    return kErrorInvalidData;

  Details::sIOCtx = &io;

  DriveTrait drive;
  io_construct_main_drive(drive);

  long long result = 0;

  if (!HeFileSystemParser{}.Format(&drive, kOpenHeFSEncodingFlagsUTF8, label)) {
    result = err_global_get() != kErrorSuccess ? err_global_get() : kErrorDiskIsCorrupted;
  } else if (Detail::hefs_check_volume(&drive, nullptr, nullptr) != kErrorSuccess) {
    result = -1;
  }

  Details::sIOCtx = nullptr;
  return result;
}

// EOF
