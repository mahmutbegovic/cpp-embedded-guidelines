// STY-01: readability-identifier-naming
class Sensor
{
  public:
    [[nodiscard]] int Read() const
    {
        return value;
    }

  private:
    int value = 0;
};
