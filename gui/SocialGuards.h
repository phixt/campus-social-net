#pragma once

#include "social_api.h"

#include <QByteArray>
#include <QString>

#include <cstring>
#include <utility>

/*
 * L4 GUI 资源守卫：
 * 严格遵循 gui/README.md 规范，仅包含 social_api.h 并负责配对调用 social_*_free()，
 * 不包含任何数据结构或业务算法逻辑。
 */

namespace social_gui {

inline QString fromUtf8(const char *s) {
    return s ? QString::fromUtf8(s) : QString();
}

inline void copyToFixedBuf(char *dst, size_t cap, const QString &text) {
    if (!dst || cap == 0) {
        return;
    }
    const QByteArray bytes = text.trimmed().toUtf8();
    const size_t n = static_cast<size_t>(bytes.size()) < (cap - 1)
                         ? static_cast<size_t>(bytes.size())
                         : (cap - 1);
    if (n > 0) {
        std::memcpy(dst, bytes.constData(), n);
    }
    dst[n] = '\0';
}

inline QString statusText(SocialStatus st) {
    return fromUtf8(social_status_str(st));
}

class EngineGuard {
public:
    explicit EngineGuard(SocialEngine *ptr = nullptr) : ptr_(ptr) {}
    ~EngineGuard() { reset(); }

    EngineGuard(const EngineGuard &) = delete;
    EngineGuard &operator=(const EngineGuard &) = delete;

    EngineGuard(EngineGuard &&other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}
    EngineGuard &operator=(EngineGuard &&other) noexcept {
        if (this != &other) {
            reset(std::exchange(other.ptr_, nullptr));
        }
        return *this;
    }

    void reset(SocialEngine *ptr = nullptr) {
        if (ptr_) {
            social_engine_destroy(ptr_);
        }
        ptr_ = ptr;
    }

    SocialEngine *get() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }

private:
    SocialEngine *ptr_;
};

template <typename T, void (*FreeFn)(T *)>
class ResultGuard {
public:
    ResultGuard() { std::memset(&value_, 0, sizeof(value_)); }
    ~ResultGuard() { FreeFn(&value_); }

    ResultGuard(const ResultGuard &) = delete;
    ResultGuard &operator=(const ResultGuard &) = delete;

    ResultGuard(ResultGuard &&other) noexcept : value_(other.value_) {
        std::memset(&other.value_, 0, sizeof(other.value_));
    }

    ResultGuard &operator=(ResultGuard &&other) noexcept {
        if (this != &other) {
            FreeFn(&value_);
            value_ = other.value_;
            std::memset(&other.value_, 0, sizeof(other.value_));
        }
        return *this;
    }

    void reset() {
        FreeFn(&value_);
        std::memset(&value_, 0, sizeof(value_));
    }

    T *ptr() { return &value_; }
    const T *ptr() const { return &value_; }
    T &ref() { return value_; }
    const T &ref() const { return value_; }
    T *operator->() { return &value_; }
    const T *operator->() const { return &value_; }

private:
    T value_;
};

using StudentListGuard = ResultGuard<SocialStudentList, social_student_list_free>;
using EdgeListGuard = ResultGuard<SocialEdgeList, social_edge_list_free>;
using TraceGuard = ResultGuard<SocialTrace, social_trace_free>;
using PathResultGuard = ResultGuard<SocialPathResult, social_path_result_free>;
using ComponentStatsGuard = ResultGuard<SocialComponentStats, social_component_stats_free>;
using RecommendListGuard = ResultGuard<SocialRecommendList, social_recommend_list_free>;
using RankListGuard = ResultGuard<SocialRankList, social_rank_list_free>;
using CommunityResultGuard = ResultGuard<SocialCommunityResult, social_community_result_free>;

} // namespace social_gui
