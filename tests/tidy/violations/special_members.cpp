// CLS-04: cppcoreguidelines-special-member-functions
class handle
{
  public:
    handle() = default;
    ~handle()
    {
        release();
    }
    handle(const handle &) = delete;

  private:
    static void release()
    {
    }
};
