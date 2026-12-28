#pragma once
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <log/log.h>
namespace android { namespace base {
enum LogSeverity { VERBOSE, DEBUG, INFO, WARNING, ERROR, FATAL };
class LogMessage {
  public:
    LogMessage(LogSeverity sev, const char* file, int line) : sev_(sev) {
        if (file) ss_ << file << ":" << line << "] ";
    }
    ~LogMessage() {
        std::string s = ss_.str();
        if (sev_ >= ERROR) fprintf(stderr, "E %s\n", s.c_str());
        else fprintf(stderr, "I %s\n", s.c_str());
        if (sev_ == FATAL) abort();
    }
    std::ostream& stream() { return ss_; }
  private:
    LogSeverity sev_;
    std::ostringstream ss_;
};
}}  // namespace android::base
#define LOG(severity) ::android::base::LogMessage(::android::base::severity, __FILE__, __LINE__).stream()
#define PLOG(severity) LOG(severity)
#define CHECK(condition) if (condition) {} else LOG(FATAL) << "CHECK failed: " #condition " "
#define CHECK_EQ(a, b) CHECK((a) == (b))
#define CHECK_NE(a, b) CHECK((a) != (b))
#define CHECK_LT(a, b) CHECK((a) < (b))
#define CHECK_LE(a, b) CHECK((a) <= (b))
#define CHECK_GT(a, b) CHECK((a) > (b))
#define CHECK_GE(a, b) CHECK((a) >= (b))
#define CHECK_NOTNULL(p) (p)
