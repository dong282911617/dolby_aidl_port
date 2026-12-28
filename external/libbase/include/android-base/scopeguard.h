#pragma once
#include <utility>
namespace android { namespace base {
template <typename F>
class ScopeGuard {
  public:
    explicit ScopeGuard(F&& f) : f_(std::forward<F>(f)) {}
    ScopeGuard(ScopeGuard&& o) : f_(std::move(o.f_)), enabled_(o.enabled_) { o.enabled_ = false; }
    ScopeGuard(const ScopeGuard&) = delete;
    ScopeGuard& operator=(const ScopeGuard&) = delete;
    ~ScopeGuard() { if (enabled_) f_(); }
    void Disable() { enabled_ = false; }
  private:
    F f_;
    bool enabled_ = true;
};
template <typename F>
ScopeGuard<F> make_scope_guard(F&& f) { return ScopeGuard<F>(std::forward<F>(f)); }
}}  // namespace
