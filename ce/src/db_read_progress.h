#ifndef DB_READ_PROGRESS_H
#define DB_READ_PROGRESS_H

#include <algorithm>
#include <cstddef>

namespace fallout {

// One instance per thread. Loading callbacks can read art and fonts while
// drawing. Those reads must never re-enter the callback or advance its count.
class DbReadProgress {
public:
    using Handler = void (*)();

    void set(Handler handler, int threshold)
    {
        handler_ = threshold > 0 ? handler : nullptr;
        threshold_ = handler_ != nullptr ? static_cast<size_t>(threshold) : 0;
        bytes_ = 0;
        ++generation_;
    }

    bool active() const { return handler_ != nullptr; }
    bool tracking() const { return active() && !inHandler_; }

    void add(size_t bytes)
    {
        const size_t generation = generation_;
        while (bytes != 0 && tracking() && generation == generation_) {
            const size_t used = (std::min)(bytes, threshold_ - bytes_);
            bytes_ += used;
            bytes -= used;
            if (bytes_ == threshold_) {
                bytes_ = 0;
                inHandler_ = true;
                handler_();
                inHandler_ = false;
            }
        }
    }

    template <typename Read>
    size_t read(size_t count, Read readBytes)
    {
        size_t total = 0;
        while (total < count) {
            const size_t remaining = count - total;
            const size_t chunk = tracking() ? (std::min)(remaining, threshold_ - bytes_) : remaining;
            const size_t got = readBytes(total, chunk);
            total += got;
            add(got);
            if (got != chunk) break;
        }
        return total;
    }

private:
    Handler handler_ = nullptr;
    size_t threshold_ = 0;
    size_t bytes_ = 0;
    size_t generation_ = 0;
    bool inHandler_ = false;
};

} // namespace fallout
#endif
