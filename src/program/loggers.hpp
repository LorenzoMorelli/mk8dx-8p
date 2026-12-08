// SPDX-License-Identifier: GPL-2.0-only
// Based on exlaunch (https://github.com/shadowninja108/exlaunch) by shadowninja108; mk8dx-8p changes (C) 2026 Lorenzo Morelli
#pragma once

#include <atomic>
#include <utility>
#include <lib/log/svc_logger.hpp>
#include <common.hpp>

/* Specify logger implementations here. */
inline exl::log::LoggerMgr<
    exl::log::SvcLogger
> LoggingImpl;

/* 5 Nov 2026: Logging.Log is called from several threads (main, rendering, loading). newlib's snprintf shares a single global
   state (_impure_ptr): with "%f" _dtoa_r uses the bigint freelist (_Balloc/_Bfree), which got corrupted without a lock
   (reads at 0x300000 in _Balloc, seen with Eden's GDB stub; crash on a real Switch). Spinlock around every line.
   5 Nov evening: waiting with svcSleepThread(0) yields the core only to threads of EQUAL priority: MainThread waiting and Prepare Thread
   (lower priority, same core) stuck inside snprintf holding the lock -> stall at the title (seen with gdb). Now the wait is a real sleep. */
/* 6 Nov 2026: MK8DX_LOG=0 (distributable build) removes the log lines: no formatting and no wait on the lock (the arguments
   are still evaluated as before: same behaviour). The builds for Eden and the "diagnostic" one use MK8DX_LOG=1. */
#ifndef MK8DX_LOG
#define MK8DX_LOG 1
#endif
struct LockedLogging {
    static constexpr int64_t kWaitNs = 100000;   /* 100 us */
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    template<typename... Args>
    void Log(Args&&... args) {
        if constexpr (!MK8DX_LOG) { ((void)args, ...); return; }
        while (busy.test_and_set(std::memory_order_acquire)) svcSleepThread(kWaitNs);   /* real sleep: lower-priority threads can run too */
        LoggingImpl.Log(std::forward<Args>(args)...);
        busy.clear(std::memory_order_release);
    }
    template<typename... Args>
    void VLog(Args&&... args) {
        if constexpr (!MK8DX_LOG) { ((void)args, ...); return; }
        while (busy.test_and_set(std::memory_order_acquire)) svcSleepThread(kWaitNs);
        LoggingImpl.VLog(std::forward<Args>(args)...);
        busy.clear(std::memory_order_release);
    }
    bool IsEnabled() const { return MK8DX_LOG && LoggingImpl.IsEnabled(); }
};
inline LockedLogging Logging;
