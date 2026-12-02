#ifndef CEG_LIFETIME_HPP
#define CEG_LIFETIME_HPP

#include <cstddef>
#include <expected>
#include <span>

#include <etl/vector.h>

namespace ceg
{

// [dma_tx]
// Owns the "in flight" state of an asynchronous transmit. The buffer is
// borrowed from start() until the transfer completes: the caller keeps it
// alive and unmodified, and can't start another transfer meanwhile.
enum class dma_error
{
    busy,
    empty
};

template <typename Channel> class dma_tx
{
  public:
    explicit dma_tx(Channel &channel) noexcept : channel_(&channel)
    {
    }

    [[nodiscard]] std::expected<void, dma_error>
    start(std::span<const std::byte> buffer) noexcept
    {
        if(busy())
        {
            return std::unexpected(dma_error::busy);
        }
        if(buffer.empty())
        {
            return std::unexpected(dma_error::empty);
        }
        channel_->start(buffer);
        return {};
    }

    // The buffer may be reused or released only once this returns false.
    [[nodiscard]] bool busy() const noexcept
    {
        return channel_->busy();
    }

  private:
    Channel *channel_; // never null: set from a reference
};
// [dma_tx]

// [subscription]
// A listener registered with a publisher stays registered exactly as long as
// its subscription object exists, so the publisher never calls a destroyed
// listener.
class listener
{
  public:
    virtual void notify(int value) noexcept = 0;

  protected:
    listener() = default;
    ~listener() = default;
    listener(const listener &) = default;
    listener &operator=(const listener &) = default;
    listener(listener &&) = default;
    listener &operator=(listener &&) = default;
};

template <std::size_t Capacity> class publisher
{
  public:
    class subscription
    {
      public:
        subscription(publisher &pub, listener &l) noexcept
            : pub_(&pub), listener_(&l), active_(pub.add(l))
        {
        }
        ~subscription()
        {
            if(active_)
            {
                pub_->remove(*listener_);
            }
        }
        subscription(const subscription &) = delete;
        subscription &operator=(const subscription &) = delete;
        subscription(subscription &&) = delete;
        subscription &operator=(subscription &&) = delete;

        // False if the publisher was full and the listener isn't registered.
        [[nodiscard]] bool active() const noexcept
        {
            return active_;
        }

      private:
        publisher *pub_;
        listener *listener_;
        bool active_;
    };

    void publish(int value) noexcept
    {
        for(listener *l : listeners_)
        {
            l->notify(value);
        }
    }

  private:
    [[nodiscard]] bool add(listener &l) noexcept
    {
        if(listeners_.full())
        {
            return false;
        }
        listeners_.push_back(&l);
        return true;
    }
    void remove(listener &l) noexcept
    {
        for(auto it = listeners_.begin(); it != listeners_.end(); ++it)
        {
            if(*it == &l)
            {
                listeners_.erase(it);
                return;
            }
        }
    }

    etl::vector<listener *, Capacity> listeners_;
};
// [subscription]

} // namespace ceg

#endif // CEG_LIFETIME_HPP
