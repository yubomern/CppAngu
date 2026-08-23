#include "PatternMatcher.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include  <iostream>

#include <unordered_map>
// Frame count above which we start checking for a repeating function
// (a signature of unbounded/infinite recursion blowing the stack).
// 20 is a pragmatic floor, not a principled one: a normal, non-recursive
// crash backtrace on this codebase rarely exceeds a handful of frames,
// while a real stack-overflow-by-recursion case reliably produces
// hundreds. 20 is comfortably below "hundreds" and comfortably above
// "a handful", so it separates the two without being tuned to an exact
// boundary; it isn't derived from a specific stack-size/frame-size
// calculation.
constexpr size_t kMinFramesForRecursionCheck = 20;



bool PatternMatcher::looksRecursive(const CrashInfo& info) {
    if (info.frames.size() < kMinFramesForRecursionCheck) return false;
    std::map<std::string, int> counts;
    for (const auto& f : info.frames) counts[f.function]++;
    for (const auto& kv : counts) {
        if (kv.second > static_cast<int>(info.frames.size()) / 2) return true;
    }
    return false;
}

void PatternMatcher::classifySigsegv(CrashInfo& info) {
    if (looksRecursive(info)) {
        info.crash_type = "STACK_OVERFLOW";
        info.root_cause = "Stack exhausted by deep/unbounded recursion in '" +
                           info.crash_function + "'";
        info.confidence = "HIGH";
        return;
    }
    if (info.fault_address == "0x0") {
        info.crash_type = "NULL_POINTER_DEREF";
        info.root_cause = "Dereference of a NULL pointer in '" + info.crash_function + "'";
        info.confidence = "HIGH";
        return;
    }
    if (!info.fault_address.empty()) {
        info.crash_type = "INVALID_MEMORY_ACCESS";
        info.root_cause = "Access to invalid/unmapped memory address " +
                           info.fault_address + " in '" + info.crash_function + "'";
        info.confidence = "MEDIUM";
        return;
    }
    info.crash_type = "SEGMENTATION_FAULT";
    info.root_cause = "Invalid memory access in '" + info.crash_function + "'";
    info.confidence = "LOW";
}

void PatternMatcher::classifySigabrt(CrashInfo& info) {
    bool sawAssert = false, sawMalloc = false;
    for (const auto& f : info.frames) {
        std::string fn = f.function;
        std::transform(fn.begin(), fn.end(), fn.begin(), ::tolower);
        if (fn.find("assert") != std::string::npos) sawAssert = true;
        if (fn.find("malloc") != std::string::npos || fn.find("free") != std::string::npos ||
            fn.find("alloc") != std::string::npos)
            sawMalloc = true;
    }
    if (sawAssert) {
        info.crash_type = "ASSERTION_FAILURE";
        info.root_cause = "Assertion failed, aborting program";
        info.confidence = "HIGH";
    } else if (sawMalloc) {
        info.crash_type = "HEAP_CORRUPTION";
        info.root_cause = "Heap corruption detected by glibc allocator (double free / "
                           "buffer overflow on heap memory)";
        info.confidence = "MEDIUM";
    } else {
        info.crash_type = "ABORT";
        info.root_cause = "Program explicitly called abort()";
        info.confidence = "LOW";
    }
}

void PatternMatcher::classifySigfpe(CrashInfo& info) {
    info.crash_type = "ARITHMETIC_ERROR";
    info.root_cause = "Arithmetic exception (e.g. division by zero or overflow) in '" +
                       info.crash_function + "'";
    info.confidence = "HIGH";
}

void PatternMatcher::classifySigill(CrashInfo& info) {
    info.crash_type = "ILLEGAL_INSTRUCTION";
    info.root_cause = "CPU attempted to execute an invalid/corrupt instruction "
                       "(often a corrupted function pointer or stack corruption) in '" +
                       info.crash_function + "'";
    info.confidence = "MEDIUM";
}

void PatternMatcher::classifySigbus(CrashInfo& info) {
    info.crash_type = "BUS_ERROR";
    info.root_cause = "Misaligned memory access or access beyond mapped file/region in '" +
                       info.crash_function + "'";
    info.confidence = "MEDIUM";
}

void PatternMatcher::classifySigtrap(CrashInfo& info) {
    info.crash_type = "TRAP";
    info.root_cause = "Trap instruction hit (breakpoint, debugger trap, or compiler-inserted "
                       "guard) in '" + info.crash_function + "'";
    info.confidence = "LOW";
}

void PatternMatcher::classifySigterm(CrashInfo& info) {
    info.crash_type = "TERMINATION";
    info.root_cause = "Process terminated by SIGTERM (kill/terminate request)";
    info.confidence = "LOW";
}

void PatternMatcher::classifySigusr1(CrashInfo& info) {
    info.crash_type = "USER_SIGNAL_1";
    info.root_cause = "Custom user-defined signal (SIGUSR1)";
    info.confidence = "LOW";
}

void PatternMatcher::classifySigusr2(CrashInfo& info) {
    info.crash_type = "USER_SIGNAL_2";
    info.root_cause = "Custom user-defined signal (SIGUSR2)";
    info.confidence = "LOW";
}

void PatternMatcher::classifySigpipe(CrashInfo& info) {
    info.crash_type = "BROKEN_PIPE";
    info.root_cause = "Write to a pipe with no reader (SIGPIPE)";
    info.confidence = "MEDIUM";
}

void PatternMatcher::classifySigalrm(CrashInfo& info) {
    info.crash_type = "TIMEOUT";
    info.root_cause = "Alarm clock timeout (SIGALRM)";
    info.confidence = "LOW";
}


void PatternMatcher::classify(CrashInfo& info) {
    if (!info.parse_ok) {
        info.crash_type = "UNKNOWN";
        info.root_cause = "Unable to classify: " + info.error_message;
        info.confidence = "LOW";
        return;
    }

    if (info.signal == "SIGSEGV") {
        
        classifySigsegv(info);
    } 
    else if (info.signal == "SIGABRT") {
     
        classifySigabrt(info);
    } 
    else if (info.signal == "SIGFPE") {
       
        classifySigfpe(info);
    } 
    else if (info.signal == "SIGILL") {
      
        classifySigill(info);
    } 
    else if (info.signal == "SIGBUS") {
      
        classifySigbus(info);
    } 
    else if (info.signal == "SIGTRAP") {
     
        classifySigtrap(info);
    } 
    else if (info.signal == "SIGTERM") {
    classifySigterm(info);
}
else if (info.signal == "SIGUSR1") {
    classifySigusr1(info);
}
else if (info.signal == "SIGUSR2") {
    classifySigusr2(info);
}
else if (info.signal == "SIGPIPE") {
    classifySigpipe(info);
}
else if (info.signal == "SIGALRM") {
    classifySigalrm(info);
}
 else {
        info.crash_type = "OTHER_" + info.signal;
        info.root_cause = "Process terminated by signal " + info.signal;
        info.confidence = "LOW";
    }
}




