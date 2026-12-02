// CON-02, CON-03, PAT-02: mailbox, critical section and sequencer, with the
// interrupt policy faked.
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "fake_irq.hpp"
#include <ceg/critical_section.hpp>
#include <ceg/mailbox.hpp>
#include <ceg/sequencer.hpp>

namespace
{
using ceg::testing::fake_irq;

class concurrency : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        fake_irq::reset();
    }
};

TEST_F(concurrency, nested_critical_sections_restore_the_outer_state)
{
    {
        const ceg::critical_section<fake_irq> outer;
        EXPECT_FALSE(fake_irq::enabled);
        {
            const ceg::critical_section<fake_irq> inner;
            EXPECT_FALSE(fake_irq::enabled);
        }
        EXPECT_FALSE(fake_irq::enabled); // inner exit doesn't re-enable
    }
    EXPECT_TRUE(fake_irq::enabled);
    EXPECT_EQ(fake_irq::depth, 0);
}

TEST_F(concurrency, critical_section_in_masked_context_keeps_interrupts_masked)
{
    fake_irq::enabled = false; // as in an interrupt handler
    {
        const ceg::critical_section<fake_irq> cs;
    }
    EXPECT_FALSE(fake_irq::enabled);
}

struct sample
{
    std::uint32_t a = 0;
    std::uint32_t b = 0;
};

TEST_F(concurrency, mailbox_is_empty_until_posted_and_after_take)
{
    ceg::mailbox<sample, fake_irq> box;
    EXPECT_FALSE(box.take().has_value());
    box.post({1, 2});
    const auto got = box.take();
    ASSERT_TRUE(got.has_value());
    EXPECT_EQ(got->a, 1U);
    EXPECT_EQ(got->b, 2U);
    EXPECT_FALSE(box.take().has_value());
    EXPECT_EQ(fake_irq::depth, 0);
    EXPECT_GE(fake_irq::saves, 3); // every access is in a critical section
}

TEST_F(concurrency, mailbox_keeps_latest_and_counts_overwrites)
{
    ceg::mailbox<std::uint32_t, fake_irq> box;
    box.post(1);
    box.post(2);
    box.post(3);
    EXPECT_EQ(box.overwritten(), 2U);
    EXPECT_EQ(box.take(), 3U);
    box.post(4); // after a take, the slot is free again
    EXPECT_EQ(box.overwritten(), 2U);
}

TEST_F(concurrency, atomic_word_mailbox_masks_payload_to_31_bits)
{
    ceg::atomic_word_mailbox box;
    EXPECT_FALSE(box.take().has_value());
    box.post(0); // zero is a valid payload, distinct from empty
    EXPECT_EQ(box.take(), 0U);
    box.post(0xFFFF'FFFFU);
    EXPECT_EQ(box.take(), 0x7FFF'FFFFU);
    EXPECT_FALSE(box.take().has_value());
}

std::vector<int> g_order;
int g_depth_in_task = -1;

void task_low()
{
    g_order.push_back(1);
    g_depth_in_task = fake_irq::depth;
}
void task_high()
{
    g_order.push_back(9);
}
void task_mid()
{
    g_order.push_back(5);
}

TEST_F(concurrency,
       sequencer_runs_highest_priority_first_outside_critical_section)
{
    g_order.clear();
    ceg::sequencer<4, fake_irq> seq;
    EXPECT_FALSE(seq.run_one());
    ASSERT_TRUE(seq.add({task_low, 1}));
    ASSERT_TRUE(seq.add({task_high, 9}));
    ASSERT_TRUE(seq.add({task_mid, 5}));
    while(seq.run_one())
    {
    }
    EXPECT_EQ(g_order, (std::vector<int>{9, 5, 1}));
    EXPECT_EQ(g_depth_in_task, 0);
    EXPECT_EQ(fake_irq::depth, 0);
}

TEST_F(concurrency, sequencer_rejects_and_counts_tasks_when_full)
{
    ceg::sequencer<2, fake_irq> seq;
    EXPECT_TRUE(seq.add({task_low, 1}));
    EXPECT_TRUE(seq.add({task_low, 1}));
    EXPECT_FALSE(seq.add({task_high, 9}));
    EXPECT_FALSE(seq.add({task_high, 9}));
    EXPECT_EQ(seq.dropped(), 2U);
    EXPECT_TRUE(seq.run_one());
    EXPECT_TRUE(seq.add({task_mid, 5})); // space again after a run
}

// Compiles only if the default constructor is usable in constant
// initialization.
[[maybe_unused]] constinit ceg::sequencer<2, fake_irq> g_constant_initialized;

} // namespace
