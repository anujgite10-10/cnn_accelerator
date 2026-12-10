/*
 * Minimal hls::stream for building the C simulation with plain g++
 * (no Vitis install). Vitis HLS uses its own header; this directory is
 * only on the include path in scripts/run_csim.sh.
 */
#ifndef SIM_SHIM_HLS_STREAM_H
#define SIM_SHIM_HLS_STREAM_H
#include <deque>
#include <stdexcept>
namespace hls {
template <typename T> class stream {
    std::deque<T> q_;
public:
    void write(const T &v) { q_.push_back(v); }
    T read() {
        if (q_.empty()) throw std::runtime_error("hls::stream read on empty stream");
        T v = q_.front(); q_.pop_front(); return v;
    }
    bool empty() const { return q_.empty(); }
    size_t size() const { return q_.size(); }
};
}
#endif
