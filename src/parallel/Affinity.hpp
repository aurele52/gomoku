#pragma once

#include <vector>
#include <stdexcept>
#include <system_error>
#include <cstdio>

#ifdef __linux__
#include <pthread.h>
#include <sched.h>
#endif

namespace GomokuParallel {

class WorkerAffinity {
public:
    explicit WorkerAffinity(int cpu) {
        if (cpu < 0)
            return;

#ifdef __linux__
        if (cpu >= CPU_SETSIZE)
            throw std::invalid_argument("CPU index exceeds CPU_SETSIZE");

        int rc = pthread_getaffinity_np(pthread_self(), sizeof(previous_), &previous_);

        if (rc != 0)
            throw std::system_error(rc, std::generic_category(), "pthread_getaffinity_np");

        cpu_set_t selected;
        CPU_ZERO(&selected);
        CPU_SET(cpu, &selected);

        rc = pthread_setaffinity_np(pthread_self(), sizeof(selected), &selected);

        if (rc != 0)
            throw std::system_error(rc, std::generic_category(), "pthread_setaffinity_np");

        active_ = true;
#else
        throw std::runtime_error("Worker affinity requires Linux");
#endif
    }

    ~WorkerAffinity() noexcept {
        const int rc = restoreImpl();

        if (rc != 0)
            std::fprintf(stderr, "CPU affinity restoration failed (%d)\n", rc);
    }

    void restore() {
        const int rc = restoreImpl();

        if (rc != 0)
            throw std::system_error(rc, std::generic_category(), "Cannot restore worker affinity");
    }

    WorkerAffinity(const WorkerAffinity&) = delete;
    WorkerAffinity& operator=(const WorkerAffinity&) = delete;

private:
    int restoreImpl() noexcept {
#ifdef __linux__
        if (active_) {
            const int rc = pthread_setaffinity_np(pthread_self(), sizeof(previous_), &previous_);

            if (rc == 0)
                active_ = false;

            return rc;
        }
#endif
        return 0;
    }

#ifdef __linux__
    cpu_set_t previous_{};
    bool active_ = false;
#endif
};

std::vector<int> requestedAffinity(unsigned threads);

} // namespace GomokuParallel
