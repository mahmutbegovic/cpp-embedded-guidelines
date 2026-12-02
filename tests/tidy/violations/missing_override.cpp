// CLS-02: modernize-use-override
class sensor
{
  public:
    virtual int read() = 0;

  protected:
    ~sensor() = default;
};

class fake_sensor final : public sensor
{
  public:
    virtual int read()
    {
        return 0;
    }
};
