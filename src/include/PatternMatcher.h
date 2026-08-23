#pragma once
#include "CrashInfo.h"
#include <string>

// Maps signal + frame/siginfo evidence to a crash_type, root_cause and
// a confidence level. Mirrors the per-signal logic from the project's
// C++ port of the original Python analyzer (CoreFileParser v4.3).
class PatternMatcher {
public:
    static void classify(CrashInfo& info);

private:
    static void classifySigsegv(CrashInfo& info);
    static void classifySigabrt(CrashInfo& info);
    static void classifySigfpe(CrashInfo& info);
    static void classifySigill(CrashInfo& info);
    static void classifySigbus(CrashInfo& info);
    static void classifySigtrap(CrashInfo& info);
    static void classifySigusr1(CrashInfo& info);
    static void classifySigusr2(CrashInfo& info);
    static void classifySigpipe(CrashInfo& info);
    static void classifySigalrm(CrashInfo& info);   
    static void classifyOtherSignal(CrashInfo& info);
    static void classifySigterm(CrashInfo& info);
    static bool looksRecursive(const CrashInfo& info);

    // Only SIGSEGV/SIGABRT/SIGFPE/SIGILL/SIGBUS/SIGTRAP get a dedicated
    // classifier: they are the signals a crash-dump analyzer actually
    // needs to distinguish (memory errors, aborts, arithmetic/illegal
    // instruction/alignment faults, traps). Any other signal (SIGHUP,
    // SIGTERM, SIGKILL, ...) falls through to the generic
    // "OTHER_<signal>" branch in classify() - those are typically
    // process-control signals, not crash causes, so a per-signal
    // classifier would just duplicate that generic branch.
};
