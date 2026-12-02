// MEM-05: behavior of config/etl_profile.h with ETL 20.49.0. Built twice, with
// and without NDEBUG, to show the behavior doesn't depend on the build type.
#include <etl/error_handler.h>
#include <etl/vector.h>
#include <gtest/gtest.h>

namespace
{
int g_etl_errors = 0;
void count_etl_error(const etl::exception &)
{
    ++g_etl_errors;
}

TEST(etl_profile, push_on_full_vector_is_reported_and_not_performed)
{
    g_etl_errors = 0;
    etl::error_handler::set_callback<count_etl_error>();
    etl::vector<int, 2> values;
    values.push_back(1);
    values.push_back(2);
    values.push_back(3);
    EXPECT_EQ(g_etl_errors, 1);
    EXPECT_EQ(values.size(), 2U);
    EXPECT_EQ(values.back(), 2);
    values.pop_back();
    values.pop_back();
    values.pop_back(); // pop on empty
    EXPECT_EQ(g_etl_errors, 2);
    EXPECT_TRUE(values.empty());
}

} // namespace
