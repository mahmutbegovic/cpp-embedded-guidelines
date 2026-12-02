#ifndef CEG_REG_HPP
#define CEG_REG_HPP

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace ceg::hw
{

// [access]
// What the bus allows on the whole register.
struct read_only
{
};
struct write_only
{
};
struct read_write
{
};

// What writing a field does (from the reference manual).
struct rw_field // ordinary read/write
{
};
struct w1c_field // write 1 clears, write 0 has no effect
{
};
struct w0c_field // write 0 clears, write 1 has no effect
{
};
// [access]

// [backend]
// The only code that dereferences a peripheral address. Host tests use a fake
// backend with the same interface instead.
struct mmio
{
    template <typename T>
    [[nodiscard]] static T load(std::uintptr_t address) noexcept
    {
        return *reinterpret_cast<const volatile T *>(address);
    }
    template <typename T>
    static void store(std::uintptr_t address, T value) noexcept
    {
        *reinterpret_cast<volatile T *>(address) = value;
    }
};
// [backend]

// [layout]
// Register layout, transcribed from the reference manual:
//   c_rw_mask        bits a read-modify-write writes back unchanged
//   c_w1c_mask       write-1-to-clear bits (written as 0 unless clearing)
//   c_w0c_mask       write-0-to-clear bits (written as 1 unless clearing)
//   c_reserved_value value every write puts into the remaining bits
//   c_read_has_side_effects  reading changes state; no read-modify-write
template <typename L>
concept RegisterLayout = requires {
    typename L::value_type;
    typename L::access;
    { L::c_address } -> std::convertible_to<std::uintptr_t>;
    { L::c_rw_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_w1c_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_w0c_mask } -> std::convertible_to<typename L::value_type>;
    { L::c_reserved_value } -> std::convertible_to<typename L::value_type>;
    { L::c_read_has_side_effects } -> std::convertible_to<bool>;
} && std::unsigned_integral<typename L::value_type>;

template <typename L>
concept Readable =
    RegisterLayout<L> && !std::same_as<typename L::access, write_only>;
template <typename L>
concept Writable =
    RegisterLayout<L> && !std::same_as<typename L::access, read_only>;
template <typename L>
concept ReadModifyWritable =
    Readable<L> && Writable<L> && !L::c_read_has_side_effects;

// A field belongs to one register layout and has one kind of write semantics,
// and its mask lies inside the matching part of the layout.
template <typename F, typename L, typename Kind>
concept FieldOf =
    std::same_as<typename F::layout, L> &&
    std::same_as<typename F::kind, Kind> && std::is_enum_v<typename F::value> &&
    std::same_as<std::underlying_type_t<typename F::value>,
                 typename L::value_type> &&
    ((std::same_as<Kind, rw_field> && (F::c_mask & ~L::c_rw_mask) == 0) ||
     (std::same_as<Kind, w1c_field> && (F::c_mask & ~L::c_w1c_mask) == 0) ||
     (std::same_as<Kind, w0c_field> && (F::c_mask & ~L::c_w0c_mask) == 0));
// [layout]

// [reg]
template <RegisterLayout Layout, typename Backend = mmio> class reg
{
  public:
    using value_type = typename Layout::value_type;

    reg() = delete;

    [[nodiscard]] static value_type read() noexcept
        requires Readable<Layout>
    {
        return Backend::template load<value_type>(Layout::c_address);
    }

    // Read-modify-write of an ordinary field. Clear-on-write flags are
    // written with their neutral value, so this never clears a flag.
    template <typename Field>
        requires FieldOf<Field, Layout, rw_field> && ReadModifyWritable<Layout>
    static void set(typename Field::value val) noexcept
    {
        const value_type kept = read() & Layout::c_rw_mask & ~Field::c_mask;
        store(kept | c_neutral | encode<Field>(val));
    }

    // Write of a write-only register: no read. Every other field is written
    // as zero, so the value must describe the whole register.
    template <typename Field>
        requires FieldOf<Field, Layout, rw_field> && Writable<Layout> &&
                 (!Readable<Layout>)
    static void write(typename Field::value val) noexcept
    {
        store(c_neutral | encode<Field>(val));
    }

    // Clears one write-1-to-clear or write-0-to-clear flag. Other flags are
    // written with their neutral value; ordinary fields are preserved, which
    // needs a read if the register has any.
    template <typename Field>
        requires(FieldOf<Field, Layout, w1c_field> ||
                 FieldOf<Field, Layout, w0c_field>) &&
                Writable<Layout> &&
                (Layout::c_rw_mask == 0 || ReadModifyWritable<Layout>)
    static void clear() noexcept
    {
        value_type kept = 0;
        if constexpr(Layout::c_rw_mask != 0)
        {
            kept = read() & Layout::c_rw_mask;
        }
        if constexpr(std::same_as<typename Field::kind, w1c_field>)
        {
            store(kept | c_neutral | Field::c_mask);
        }
        else
        {
            store(kept | (c_neutral & ~Field::c_mask));
        }
    }

  private:
    static_assert((Layout::c_rw_mask & Layout::c_w1c_mask) == 0 &&
                      (Layout::c_rw_mask & Layout::c_w0c_mask) == 0 &&
                      (Layout::c_w1c_mask & Layout::c_w0c_mask) == 0,
                  "register layout masks must not overlap");

    // Writes that leave every flag alone: write-1-to-clear bits 0,
    // write-0-to-clear bits 1, remaining bits their documented value.
    static constexpr value_type c_neutral = static_cast<value_type>(
        Layout::c_w0c_mask |
        (Layout::c_reserved_value &
         ~(Layout::c_rw_mask | Layout::c_w1c_mask | Layout::c_w0c_mask)));

    template <typename Field>
    static constexpr value_type encode(typename Field::value val) noexcept
    {
        return static_cast<value_type>(
            (static_cast<value_type>(val) << Field::c_position) &
            Field::c_mask);
    }

    // Operands are value_type; integer promotion can widen narrower types to
    // int, so narrow back once here.
    template <std::integral V> static void store(V value) noexcept
    {
        Backend::template store<value_type>(Layout::c_address,
                                            static_cast<value_type>(value));
    }
};
// [reg]

// [field]
template <typename Layout, typename Kind, unsigned Position, unsigned Width>
struct field
{
    using layout = Layout;
    using kind = Kind;
    using value_type = typename Layout::value_type;

    static_assert(Width > 0 && Position + Width <=
                                   std::numeric_limits<value_type>::digits,
                  "field doesn't fit the register");

    static constexpr value_type c_position = Position;
    static constexpr value_type c_mask = static_cast<value_type>(
        ((value_type{1} << (Width - 1) << 1) - 1) << Position);
    static constexpr value_type c_max =
        static_cast<value_type>(c_mask >> Position);
};

// A field whose value is a number checked at compile time.
template <typename Field, typename Field::value_type Value>
struct constant : Field
{
    static_assert(Value <= Field::c_max, "value doesn't fit the field");
    enum class value : typename Field::value_type
    {
        val = Value
    };
};
// [field]

} // namespace ceg::hw

#endif // CEG_REG_HPP
