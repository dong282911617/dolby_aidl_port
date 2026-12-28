#pragma once
#include <unistd.h>
#include <errno.h>
namespace android { namespace base {

class borrowed_fd {
  public:
    borrowed_fd() : fd_(-1) {}
    explicit borrowed_fd(int fd) : fd_(fd) {}
    int get() const { return fd_; }
    bool ok() const { return fd_ != -1; }
    operator int() const { return fd_; }
    void reset(int fd = -1) { fd_ = fd; }
    int release() { int f = fd_; fd_ = -1; return f; }
  protected:
    int fd_;
};

class unique_fd {
  public:
    unique_fd() : fd_(-1) {}
    explicit unique_fd(int fd) : fd_(fd) {}
    unique_fd(unique_fd&& o) noexcept : fd_(o.release()) {}
    unique_fd& operator=(unique_fd&& o) noexcept { reset(o.release()); return *this; }
    unique_fd(const unique_fd&) = delete;
    unique_fd& operator=(const unique_fd&) = delete;
    ~unique_fd() { reset(); }
    int get() const { return fd_; }
    bool ok() const { return fd_ != -1; }
    int release() { int f = fd_; fd_ = -1; return f; }
    void reset(int fd = -1) {
        if (fd_ != -1) { while (close(fd_) == -1 && errno == EINTR) {} }
        fd_ = fd;
    }
    operator int() const { return fd_; }
    operator borrowed_fd() const { return borrowed_fd(fd_); }
  private:
    int fd_;
};
}}  // namespace
