// TYP-08: cppcoreguidelines-pro-type-member-init
class counter
{
  public:
    counter()
    {
    }
    [[nodiscard]] int value() const
    {
        return value_;
    }

  private:
    int value_;
};
