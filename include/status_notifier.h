#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>

enum task_status { kTaskRunning = 0, kTaskComplete };

template <typename StatusOrderedEnum>
class status_notifier {
public:
    status_notifier(): m_status(StatusOrderedEnum(0)) { }

    StatusOrderedEnum value() const {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_status;
    }

    // Wake waiters so each can check its requested status.
    void set(StatusOrderedEnum new_status) {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_status = new_status;
        m_condition.notify_all();
    }

    void wait_for_status(StatusOrderedEnum request) {
        std::unique_lock<std::mutex> lock(m_mutex);
        m_condition.wait(lock, [&] { return m_status >= request; });
    }

    bool wait_until(StatusOrderedEnum request, std::chrono::steady_clock::time_point deadline) {
        std::unique_lock<std::mutex> lock(m_mutex);
        return m_condition.wait_until(lock, deadline, [&] { return m_status >= request; });
    }

private:
    StatusOrderedEnum m_status;
    std::condition_variable m_condition;
    mutable std::mutex m_mutex;
};
