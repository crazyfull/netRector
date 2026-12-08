#ifndef NETRECTOR_NETSTATS_H
#define NETRECTOR_NETSTATS_H

#include <atomic>
#include <cstdint>

namespace netrector {

// Bytes that the sockets of this process have received and sent since it started (payload bytes: with TLS the bytes
// before encryption / after decryption; UDP datagram sizes). Counted with relaxed atomics, read from any thread.
struct NetStats
{
    static std::atomic<uint64_t> &rxCounter() { static std::atomic<uint64_t> v{0}; return v; }
    static std::atomic<uint64_t> &txCounter() { static std::atomic<uint64_t> v{0}; return v; }

    static void addRx(uint64_t n) { rxCounter().fetch_add(n, std::memory_order_relaxed); }
    static void addTx(uint64_t n) { txCounter().fetch_add(n, std::memory_order_relaxed); }
    static uint64_t rx() { return rxCounter().load(std::memory_order_relaxed); }
    static uint64_t tx() { return txCounter().load(std::memory_order_relaxed); }
};

} // namespace netrector

#endif // NETRECTOR_NETSTATS_H
