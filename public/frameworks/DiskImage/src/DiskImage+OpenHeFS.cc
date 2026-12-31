// SPDX-License-Identifier: Apache-2.0
// Copyright 2024-2026, Amlal El Mahrouss (amlal@nekernel.org)
// Licensed under the Apache License, Version 2.0 (see LICENSE file)
// Official repository: https://github.com/ne-app-eu/krnl

#include <DiskImage/headers/DiskImage.h>
#include <SystemKit/Err.h>

#include "DiskImage+OpenHeFS.h"

/// @file DiskImage+OpenHeFS.cpp
/// @brief Writes an OpenHeFS volume into a disk image, after its EPM boot block.
/// @note The format itself is the kernel's (DiskImage+OpenHeFSKernel.cc), so images always match
/// what the kernel mounts. The EPM block takes the first sectors; OpenHeFS starts on the next one.

/// @brief Size of the EPM boot block at the start of the image (see FirmwareKit/EPM.h).
#define kDIEpmBlockLen (512U)

namespace Details {
struct IDIImage _FINAL {
  IORef f_Handle{nullptr};
};

Bool di_read_internal(VoidPtr ctx, UInt64 offset, VoidPtr buf, UInt64 len) {
  auto img = static_cast<IDIImage*>(ctx);

  if (!img) return false;

  if (::IoSeekFile(img->f_Handle, offset) != offset) return false;
  return ::IoReadFileII(img->f_Handle, buf, len) == kErrorSuccess;
}

Bool di_write_internal(VoidPtr ctx, UInt64 offset, VoidPtr buf, UInt64 len) {
  auto img = static_cast<IDIImage*>(ctx);

  if (!img) return false;

  if (::IoSeekFile(img->f_Handle, offset) != offset) return false;
  return ::IoWriteFile(img->f_Handle, buf, len) == kErrorSuccess;
}

VoidPtr di_alloc_internal(UInt64 len) {
  return ::MmCreateHeap(len, 0);
}

Void di_release_internal(VoidPtr ptr) {
  ::MmDestroyHeap(ptr);
}

Void di_fatal_internal(const char* why) {
  if (!why) return;

  ::PrintOut(nullptr, "DiskImage: OpenHeFS: fatal: %s\n", why);
  ::ThrExitMainThread(kDIFailureStatus);
}
} // namespace Details

/// @brief Format OpenHeFS over an EPM disk.
/// @param img disk image structure.
/// @return Status code upon completion.
SInt32 DI::DIFormatFilesystemOpenHeFS(struct DI_DISK_IMAGE& img) {
  if (img.sector_sz <= 0 || (img.sector_sz % kDISectorSz) != 0) return kDIFailureStatus;
  if (*img.out_name == 0 || *img.disk_name == 0) return kDIFailureStatus;
  if (img.disk_sz < kDIMinDiskSz || img.disk_sz % img.sector_sz != 0) return kDIFailureStatus;

  Details::IDIImage image;
  image.f_Handle = ::IoOpenFile(img.out_name, nullptr);

  if (!image.f_Handle) {
    if (!::FsCreateFile(img.out_name)) return kDIFailureStatus;
    image.f_Handle = ::IoOpenFile(img.out_name, nullptr);
  }

  if (!image.f_Handle) return kDIFailureStatus;

  const UInt64 sector = static_cast<UInt64>(img.sector_sz);

  OpenHeFS::DI_HEFS_IO io{};
  io.f_Read    = Details::di_read_internal;
  io.f_Write   = Details::di_write_internal;
  io.f_Alloc   = Details::di_alloc_internal;
  io.f_Release = Details::di_release_internal;
  io.f_Fatal   = Details::di_fatal_internal;
  io.f_Ctx     = &image;
  io.f_Size    = img.disk_sz;
  io.f_Sector  = sector;
  io.f_PartLba = (kDIEpmBlockLen + sector - 1) / sector;

  char8_t label[kDIDiskNameLen + 1] = {};
  for (SizeT index = 0; index < kDIDiskNameLen && img.disk_name[index] != 0; ++index)
    label[index] = static_cast<char8_t>(img.disk_name[index]);

  long long status = OpenHeFS::di_hefs_format(io, label);

  /// @note Give the image its full length: the data region is never written by a format.
  if (status == 0) {
    UInt8 zero[kDISectorSz] = {};
    if (!di_write_internal(&image, img.disk_sz - kDISectorSz, zero, kDISectorSz)) status = -1;
  }

  ::IoCloseFile(image.f_Handle);
  image.f_Handle = nullptr;

  return status == 0 ? kDISuccessStatus : kDIFailureStatus;
}

// EOF
