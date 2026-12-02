#include "parallel/Affinity.hpp"
#include "parallel/ParallelConfig.hpp"
#include <pthread.h>
#include <sched.h>
#include <stdexcept>
#include <system_error>
#include <vector>

#include <algorithm>
#include <cstdlib>
#include <sstream>
#include <string>

namespace GomokuParallel {

std::vector<int> requestedAffinity(unsigned threads) {
    const char* env = configuration.affinity.c_str();

    if (!env || !*env)
        return {};

#ifndef __linux__
    (void)threads;

    throw std::runtime_error("Worker affinity requires Linux");
#else
    cpu_set_t allowed;

    const int rc = pthread_getaffinity_np(pthread_self(), sizeof(allowed), &allowed);

    if (rc != 0)
        throw std::system_error(rc, std::generic_category(), "Cannot read owner affinity");

    std::vector<int> cpus;

    const std::string specification(env);

    if (specification.front() == ',' || specification.back() == ',')
        throw std::invalid_argument("Invalid affinity list");

    std::istringstream input(specification);
    std::string token;

    while (std::getline(input, token, ',')) {
        if (token.empty() || token.find_first_not_of("0123456789") != std::string::npos)
            throw std::invalid_argument("Invalid affinity CPU index");

        const int cpu = std::stoi(token);

        if (cpu < 0 || cpu >= CPU_SETSIZE || !CPU_ISSET(cpu, &allowed))
            throw std::invalid_argument("Affinity CPU not allowed");

        if (std::find(cpus.begin(), cpus.end(), cpu) != cpus.end())
            throw std::invalid_argument("Duplicate affinity CPU");

        cpus.push_back(cpu);
    }

    if (cpus.size() != threads)
        throw std::invalid_argument("Affinity CPU count must match threads");

    return cpus;
#endif
}

} // namespace GomokuParallel
