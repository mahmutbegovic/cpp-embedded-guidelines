#ifndef CEG_ACCELEROMETER_HPP
#define CEG_ACCELEROMETER_HPP

#include <cmath>

namespace ceg
{

class accelerometer
{
  public:
    struct data
    {
        float x = 0.0F;
        float y = 0.0F;
        float z = 0.0F;
    };

    virtual data get_data() noexcept = 0;

  protected:
    accelerometer() = default;
    ~accelerometer() = default;
    accelerometer(const accelerometer &) = default;
    accelerometer &operator=(const accelerometer &) = default;
    accelerometer(accelerometer &&) = default;
    accelerometer &operator=(accelerometer &&) = default;
};

// [tap_detector]
// Reports a tap when any axis changes by more than the threshold between
// consecutive samples. Hardware-independent: runs on the target and the host.
class tap_detector
{
  public:
    explicit tap_detector(accelerometer &accel) noexcept : accel_(&accel)
    {
    }

    [[nodiscard]] bool run() noexcept
    {
        const auto current = accel_->get_data();
        if(!has_previous_)
        {
            previous_ = current;
            has_previous_ = true;
            return false;
        }
        const bool tap = std::fabs(current.x - previous_.x) > c_threshold ||
                         std::fabs(current.y - previous_.y) > c_threshold ||
                         std::fabs(current.z - previous_.z) > c_threshold;
        previous_ = current;
        return tap;
    }

  private:
    static constexpr float c_threshold = 0.5F;
    accelerometer *accel_; // never null: set from a reference
    accelerometer::data previous_{};
    bool has_previous_ = false;
};
// [tap_detector]

} // namespace ceg

#endif // CEG_ACCELEROMETER_HPP
