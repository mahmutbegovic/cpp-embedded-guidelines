// Must fail to link: std::pmr with a static buffer and a null upstream
// resource still links libstdc++'s new_delete_resource (MEM-04).
#include <array>
#include <cstddef>
#include <memory_resource>
#include <vector>
void *volatile g_sink;
int main()
{
    std::array<std::byte, 64> buffer{};
    std::pmr::monotonic_buffer_resource resource{
        buffer.data(), buffer.size(), std::pmr::null_memory_resource()};
    std::pmr::vector<int> values{&resource};
    values.push_back(1);
    g_sink = values.data();
    return 0;
}
