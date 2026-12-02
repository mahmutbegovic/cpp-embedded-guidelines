#ifndef CEG_TESTS_FAKE_ACCELEROMETER_HPP
#define CEG_TESTS_FAKE_ACCELEROMETER_HPP

#include <cstddef>
#include <span>

#include <ceg/accelerometer.hpp>
#include <ceg/expects.hpp>

namespace ceg::testing
{

// [fake_accelerometer]
// Replays a sequence of samples, then repeats the last one. The samples are
// borrowed: the caller keeps them alive for the fake's lifetime.
class fake_accelerometer final : public accelerometer
{
  public:
    explicit fake_accelerometer(std::span<const data> samples) noexcept
        : samples_(samples)
    {
        expects(!samples_.empty());
    }

    data get_data() noexcept override
    {
        const data sample = samples_[index_];
        if(index_ + 1 < samples_.size())
        {
            ++index_; // saturates at the last sample
        }
        return sample;
    }

  private:
    std::span<const data> samples_;
    std::size_t index_ = 0;
};
// [fake_accelerometer]

} // namespace ceg::testing

#endif // CEG_TESTS_FAKE_ACCELEROMETER_HPP
