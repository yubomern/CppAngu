#include "CoreFileParser.h"
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <memory>
#include <regex>
#include <sstream>
#include <vector>
#include <unordered_set>

namespace fs = std::filesystem;

namespace {

// Runs a shell command and captures combined stdout+stderr.
std::string execCapture(const std::string& cmd) {
    std::string fullCmd = cmd + " 2>&1";
    std::array<char, 4096> buffer{};
    std::string result;
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(fullCmd.c_str(), "r"), pclose);
    if (!pipe) return result;
    size_t n;
    while ((n = fread(buffer.data(), 1, buffer.size(), pipe.get())) > 0) {
        result.append(buffer.data(), n);
    }
    return result;
}

std::string shellQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

std::string rtrim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    return s;
}

} // namespace

std::string CoreFileParser::nowTimestamp() {
    auto t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tmBuf{};

    

   if (localtime_r(&t, &tmBuf) == nullptr) {
    std::cerr << "[CoreFileParser] Failed to convert current time\n";
    return "";
   }

    std::ostringstream oss;
    oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

std::string CoreFileParser::detectExecutable(const std::string& coreFilePath) {

    std::string out = execCapture("file " + shellQuote(coreFilePath));
    std::smatch m;
    std::regex execfnPlatformRe(R"(execfn:\s*'(.+)',\s*platform:)");
    if (std::regex_search(out, m, execfnPlatformRe)) {
        return m[1].str();
    }

    std::regex execfnRe(R"(execfn:\s*'([^']+)')");
    if (std::regex_search(out, m, execfnRe)) {
        return m[1].str();
    }
    // Fallback: "from '<path> <args>', real uid: ..." - same embedded-quote
    // problem as execfn, same fix (anchor on the next known field).
    std::regex fromUidRe(R"(from\s+'(.+)',\s*real uid:)");
    if (std::regex_search(out, m, fromUidRe)) {
        std::string cmdline = m[1].str();
        return cmdline.substr(0, cmdline.find_first_of(" \t"));
    }
    std::regex fromRe(R"(from\s+'([^'\s]+))");
    if (std::regex_search(out, m, fromRe)) {
        return m[1].str();
    }
    return "";
}

std::string CoreFileParser::resolveExecutablePath(const std::string& executableHint,
                                                    const std::string& coreFilePath) {
    if (executableHint.empty()) return executableHint;

    std::error_code ec;
    if (fs::exists(executableHint, ec)) {
        return fs::absolute(executableHint, ec).string();
    }

    std::string base = fs::path(executableHint).filename().string();
    if (base.empty()) return executableHint;

    fs::path coreDir = fs::path(coreFilePath).parent_path();
    if (coreDir.empty()) coreDir = ".";
    fs::path projectRoot = coreDir / "..";
 
    fs::path searchRoot = projectRoot / "..";

    std::vector<fs::path> candidateDirs = {
        coreDir,
        projectRoot,
        projectRoot / "test_apps",
        projectRoot / "bin",
        projectRoot / "build",
        searchRoot,
        searchRoot / "test_apps",
        searchRoot / "bin",
        searchRoot / "build",
    };

    auto isRunnableFile = [](const fs::path& p) {
        std::error_code ec2;
        if (!fs::is_regular_file(p, ec2)) return false;
        auto perms = fs::status(p, ec2).permissions();
        constexpr fs::perms kAnyExec =
            fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec;
        return (perms & kAnyExec) != fs::perms::none;
    };

    
    // like matching build-id via `readelf -n`), but it stops the ambiguity
    // from being invisible.
    std::vector<fs::path> matches;
    for (const auto& dir : candidateDirs) {
        fs::path candidate = dir / base;
        if (isRunnableFile(candidate)) {
            matches.push_back(candidate);
        }
    }
    if (matches.size() > 1) {
        std::cerr << "Warning: " << matches.size() << " candidates named '" << base
                   << "' found near " << coreFilePath << "; using " << matches.front()
                   << " (pass --exe explicitly to disambiguate)\n";
    }
    if (!matches.empty()) {
        return fs::absolute(matches.front(), ec).string();
    }


    constexpr int kMaxSearchDepth = 5;
    if (fs::exists(searchRoot, ec)) {
        for (auto it = fs::recursive_directory_iterator(
                 searchRoot, fs::directory_options::skip_permission_denied, ec);
             it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (ec) break;
            if (it.depth() > kMaxSearchDepth) {
                it.disable_recursion_pending();
                continue;
            }
            const fs::path& p = it->path();
            if (p.filename() == base && isRunnableFile(p)) {
                return fs::absolute(p, ec).string();
            }
        }
    }

    
    std::cerr << "Note: could not locate an executable named '" << base
               << "' under " << projectRoot << " or " << searchRoot
               << "; pass --exe explicitly if auto-detection picked the wrong path.\n";
    return executableHint;
}

std::string CoreFileParser::runGdbBatch(const std::string& executable,
                                         const std::string& coreFilePath) {

    std::ostringstream cmd;
    cmd << "gdb -batch -nx "
        << "-ex " << shellQuote("set pagination off")
        << " -ex " << shellQuote("set width 0");
    if (!executable.empty()) {
        cmd << " " << shellQuote(executable) << " " << shellQuote(coreFilePath);
    } else {
      
        cmd << " -ex " << shellQuote("core-file " + coreFilePath);
    }
    cmd << " -ex " << shellQuote("echo \\n===SIGINFO===\\n")
        << " -ex " << shellQuote("print $_siginfo")
        << " -ex " << shellQuote("echo \\n===BACKTRACE===\\n")
        << " -ex " << shellQuote("bt full")
        << " -ex " << shellQuote("echo \\n===FRAME0===\\n")
        << " -ex " << shellQuote("frame 0")
        << " -ex " << shellQuote("info args")
        << " -ex " << shellQuote("info locals")
        << " -ex " << shellQuote("echo \\n===THREADS===\\n")
        << " -ex " << shellQuote("info threads");
    std::string output = execCapture(cmd.str());
    if (output.empty()) {
    std::cerr << "[CoreFileParser] Failed to run gdb command\n";
    return "";
    }  
    return output   ;
}

void CoreFileParser::parseSignalSection(const std::string& gdbOutput, CrashInfo& info) {
    std::smatch m;

    // "Program terminated with signal SIGSEGV, Segmentation fault."
    std::regex sigLineRe(R"(Program terminated with signal (\w+),\s*([^\.\n]+))");
    if (std::regex_search(gdbOutput, m, sigLineRe)) {
        info.signal = m[1].str();
        info.signal_desc = m[2].str();
    }

    // si_addr = 0x... from $_siginfo
    std::regex addrRe(R"(si_addr\s*=\s*(0x[0-9a-fA-F]+))");
    if (std::regex_search(gdbOutput, m, addrRe)) {
        info.fault_address = m[1].str();
    }

    if (info.signal.empty()) {
        // Some GDB versions phrase the "Program terminated with signal"
       
        size_t sigStart = gdbOutput.find("===SIGINFO===");
        size_t sigEnd = gdbOutput.find("===BACKTRACE===");
        std::string sigSection =
            (sigStart != std::string::npos)
                ? gdbOutput.substr(sigStart,
                                    sigEnd == std::string::npos ? std::string::npos
                                                                 : sigEnd - sigStart)
                : gdbOutput;
       

static const std::regex sigRe(R"(\b(SIG[A-Z]+)\b)");
static const std::unordered_set<std::string> validSignals = {
    "SIGHUP","SIGINT","SIGQUIT","SIGILL","SIGTRAP","SIGABRT","SIGBUS","SIGFPE","SIGKILL",
    "SIGUSR1","SIGSEGV","SIGUSR2","SIGPIPE","SIGALRM","SIGTERM","SIGSTKFLT","SIGCHLD",
    "SIGCONT","SIGSTOP","SIGTSTP","SIGTTIN","SIGTTOU","SIGURG","SIGXCPU","SIGXFSZ",
    "SIGVTALRM","SIGPROF","SIGWINCH","SIGIO","SIGPWR","SIGSYS"
};

std::smatch m;
if (std::regex_search(sigSection, m, sigRe)) {
    std::string sig = m[1].str();
    if (validSignals.count(sig)) {
        info.signal = sig;   // signal validé
    }
}
    }
}

namespace {


bool splitNameAndArgs(const std::string& s, std::string& name, std::string& args) {
    std::string trimmed = rtrim(s);
    if (trimmed.empty() || trimmed.back() != ')') return false;
    int depth = 0;
    for (int i = static_cast<int>(trimmed.size()) - 1; i >= 0; --i) {
        if (trimmed[i] == ')') {
            ++depth;
        } else if (trimmed[i] == '(') {
            --depth;
            if (depth == 0) {
                args = trimmed.substr(i + 1, trimmed.size() - i - 2);
                name = rtrim(trimmed.substr(0, i));
                return true;
            }
        }
    }
    return false; // unbalanced parens - give up, caller keeps whole string
}

} // namespace

void CoreFileParser::parseBacktraceSection(const std::string& gdbOutput, CrashInfo& info) {
    size_t btStart = gdbOutput.find("===BACKTRACE===");
    size_t btEnd = gdbOutput.find("===FRAME0===");
    if (btStart == std::string::npos) return;
    std::string btSection = gdbOutput.substr(
        btStart, btEnd == std::string::npos ? std::string::npos : btEnd - btStart);

    // Only the frame prefix is matched with a regex: "#N  [0xADDR in ]".
    // Everything after it (name, args, optional "at file:line") is parsed
    // by splitNameAndArgs()/atSuffixRe below, so an odd function name can
    // never make the whole frame vanish - at worst it degrades to
    // "function = <raw text>, args = ''".
    static const std::regex frameHeadRe(R"(^#(\d+)\s+(?:(0x[0-9a-fA-F]+)\s+in\s+)?(.*)$)");
    static const std::regex atSuffixRe(R"(^(.*?)\s+at\s+(\S+):(\d+)\s*$)");

    std::istringstream lines(btSection);
    std::string line;
    while (std::getline(lines, line)) {
        std::smatch m;
        if (!std::regex_match(line, m, frameHeadRe)) continue; // skip "  var = value" lines

        StackFrame frame;
        frame.index = std::stoi(m[1].str());
        frame.address = m[2].str();
        std::string rest = m[3].str();

        std::smatch am;
        if (std::regex_match(rest, am, atSuffixRe)) {
            rest = am[1].str();
            frame.file = am[2].str();
            frame.line = am[3].str();
        }

        std::string name, args;
        if (splitNameAndArgs(rest, name, args)) {
            frame.function = name;
            frame.args = args;
        } else {
            frame.function = rtrim(rest);
        }

        info.frames.push_back(frame);
    }

    // Build a flattened stack_trace string (escaped newlines for CSV safety).
    std::ostringstream trace;
    for (const auto& f : info.frames) {
        trace << "#" << f.index << " " << f.function << "(" << f.args << ")";
        if (!f.file.empty()) trace << " at " << f.file << ":" << f.line;
        trace << " | ";
    }
    info.stack_trace = trace.str();
}


void CoreFileParser::parseCrashFrame(CrashInfo& info) {
    if (info.frames.empty()) return;

    // Library/runtime frames (glibc, pthreads...) are usually built with
    // debug info too, so "has a file" alone isn't enough to mean "user
    // code" - e.g. a SIGABRT backtrace routinely has #0..#6 sitting in
    // "./nptl/pthread_kill.c", "./stdlib/abort.c", "./assert/assert.c"
    // before reaching the frame that actually called assert(). Those
    // paths are baked into libc's debug info at the machine libc was
    // built on and essentially never exist on the analysis machine, so
    // checking real existence is a good proxy for "this is the user's
    // own source, not a library's".
    auto fileLooksReal = [&info](const StackFrame& f) {
        if (f.file.empty()) return false;
        std::error_code ec;
        fs::path p(f.file);
        if (fs::exists(p, ec)) return true; // absolute compile paths (the common case)

        // Relative debug paths (e.g. built from a script with a relative
        // source arg): try resolving against a few likely project roots.
        std::vector<fs::path> bases;
        fs::path coreDir = fs::path(info.core_file).parent_path();
        if (!coreDir.empty()) { bases.push_back(coreDir); bases.push_back(coreDir / ".."); }
        fs::path exeDir = fs::path(info.executable).parent_path();
        if (!exeDir.empty()) { bases.push_back(exeDir); bases.push_back(exeDir / ".."); }

        for (const auto& base : bases) {
            if (fs::exists(base / p, ec)) return true;
        }
        return false;
    };

    const StackFrame* chosen = nullptr;
    // Lambda pour détecter si un frame appartient au code utilisateur
    auto isUserCode = [](const StackFrame& f) {
        return !f.file.empty() &&
            (f.file.find("/src/") != std::string::npos ||
                f.file.find("/app/") != std::string::npos);
    } ;
    for (const auto& f : info.frames) {
        if (fileLooksReal(f)&& f.file.find("/usr/") == std::string::npos && isUserCode(f)) { chosen = &f; break; }
    }
    if (!chosen) {
        // Fall back to the previous heuristic (first frame with *any*
        // file info) so we still prefer a frame over frame 0 when
        // analyzing a core file away from where its sources live.
        for (const auto& f : info.frames) {
            if (!f.file.empty()) { chosen = &f; break; }
        }
    }
    if (!chosen) chosen = &info.frames.front();

    info.crash_function = chosen->function;
    info.crash_file = chosen->file;
    info.crash_line = chosen->line;
    info.crash_args = chosen->args;
}

CrashInfo CoreFileParser::parse(const std::string& coreFilePath,
                                 const std::string& executableHint) {
    CrashInfo info;
    info.timestamp = nowTimestamp();
    info.core_file = coreFilePath;

    std::string executable = executableHint.empty()
                                  ? detectExecutable(coreFilePath)
                                  : executableHint;
    executable = resolveExecutablePath(executable, coreFilePath);
    info.executable = executable;

    if (executable.empty()) {
        info.parse_ok = false;
        info.error_message = "Could not determine originating executable for core file";
        return info;
    }

    std::string gdbOutput = runGdbBatch(executable, coreFilePath);

    // GDB doesn't fail loudly when "file <exe>" or "core-file <core>"
    // can't do what was asked - its exit code stays 0 either way (verified
    // empirically: an unopenable executable and a mismatched executable
    // both leave GDB happily analyzing whatever it *does* have). Left
    // unchecked, that can silently produce a technically non-empty but
    // useless result (e.g. crash_function == "??" with no file/line).
    // Surface both known failure phrasings instead of ignoring them.
    std::vector<std::string> gdbWarnings;
    if (gdbOutput.find(executable + ": No such file or directory") != std::string::npos) {
        gdbWarnings.push_back("GDB could not open executable '" + executable + "'");
    }
    if (gdbOutput.find("core file may not match specified executable file") !=
        std::string::npos) {
        gdbWarnings.push_back("GDB warned the core file may not match '" + executable + "'");
    }

    parseSignalSection(gdbOutput, info);
    parseBacktraceSection(gdbOutput, info);
    parseCrashFrame(info);

    info.parse_ok = !info.signal.empty() && !info.frames.empty();
    if (!info.parse_ok && info.error_message.empty()) {
        info.error_message = "GDB output did not match expected format";
    }
    for (const auto& w : gdbWarnings) {
        info.error_message = info.error_message.empty() ? w : (info.error_message + "; " + w);
    }

    return info;
}
