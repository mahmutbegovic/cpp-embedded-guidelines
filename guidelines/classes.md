# Classes

Class design: interfaces, dependencies and ownership.

### CLS-01 Use virtual interfaces for runtime substitution and test fakes; keep them small, with a protected non-virtual destructor

```cpp
class accelerometer
{
  public:
    struct data
    {
        float x;
        float y;
        float z;
    };

    virtual data get_data() = 0;

  protected:
    ~accelerometer() = default;
};
```

An interface holds pure virtual operations and no data. The protected
non-virtual destructor prevents deleting an object through the interface at no
cost (there is no heap to delete from;
[MEM-01](memory.md#mem-01-no-dynamic-allocation)) and needs no vtable entry.

Use an interface when one call site serves several implementations chosen at
run time, or when code must run against a fake on the host
([PAT-05](patterns.md#pat-05-keep-algorithms-hardware-independent-and-test-them-on-the-host-with-fakes)).
Otherwise prefer static polymorphism
([TPL-04](templates.md#tpl-04-use-static-polymorphism-when-the-type-is-fixed-at-build-time)).

### CLS-02 Mark every override `override`

```cpp
class adxl345 : public accelerometer
{
  public:
    data get_data() override;
};
```

A signature mismatch with the base becomes a compile error instead of a new,
unrelated function.

### CLS-03 Inject dependencies by reference through the constructor

```cpp
class tap_detector
{
  public:
    explicit tap_detector(accelerometer &accel) : accel_(&accel)
    {
    }

  private:
    accelerometer *accel_; // never null: set from a reference
};
```

The dependency is explicit, can't be null, and the caller decides which
implementation (or fake) to pass. Store it as a pointer, not a reference
member: a reference member makes the class copy-constructible but not
assignable (Core Guidelines C.12). The referenced object must outlive the
user; with static allocation, construct both at the same scope or the
dependency first.

### CLS-04 Follow the rule of zero; a class that owns a resource declares or deletes all five special member functions

Most classes own no resource directly and declare none of the copy and move
operations or the destructor. That includes a class that holds a resource
through a member that manages it: the member's special functions decide, and
the class follows the rule of zero.

```cpp
class logger
{
    file out_; // file manages the handle; logger declares nothing
};
```

A class that manages a raw resource itself (a C handle, a peripheral, a
masked interrupt state) defines what copying and moving mean, or forbids
them, and declares all five:

```cpp
class file
{
  public:
    explicit file(const char *name);
    ~file();

    file(const file &) = delete;
    file &operator=(const file &) = delete;
    file(file &&) = delete;
    file &operator=(file &&) = delete;
};
```

Otherwise the compiler-generated copy releases the same resource twice. A
class with a deleted copy or move can't be a member of a class that is
copied or moved; `logger` above is then neither copyable nor movable either,
which is what its ownership requires.
`cppcoreguidelines-special-member-functions` checks that the five are
declared together ([STY-03](style.md#sty-03-pass-the-provided-clang-tidy)).
