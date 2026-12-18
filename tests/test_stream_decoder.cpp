#include <gtest/gtest.h>

#include <vector>

#include "fleet/stream_decoder.hpp"

using namespace fleet;

namespace {

Command cmd(std::uint64_t seq) {
  Command c;
  c.robot_id = 7;
  c.epoch = 2;
  c.seq = seq;
  c.type = CommandType::MoveTo;
  c.cell_x = static_cast<std::int32_t>(seq);
  c.cell_y = -3;
  return c;
}

std::vector<std::uint8_t> stream(std::initializer_list<std::uint64_t> seqs) {
  std::vector<std::uint8_t> out;
  for (auto s : seqs) {
    const auto b = encode(cmd(s));
    out.insert(out.end(), b.begin(), b.end());
  }
  return out;
}

}  //namespace

TEST(StreamDecoder, StartsEmpty) {
  CommandStreamDecoder d;
  EXPECT_FALSE(d.broken());
  EXPECT_EQ(d.buffered(), 0U);
  EXPECT_TRUE(d.feed(nullptr, 0).empty());
}

TEST(StreamDecoder, OneWholeFrame) {
  CommandStreamDecoder d;
  const auto bytes = stream({1});
  const auto out = d.feed(bytes.data(), bytes.size());
  ASSERT_EQ(out.size(), 1U);
  EXPECT_EQ(out[0], cmd(1));
  EXPECT_EQ(d.buffered(), 0U);
}

TEST(StreamDecoder, SeveralFramesInOneRead) {
  CommandStreamDecoder d;
  const auto bytes = stream({1, 2, 3});
  const auto out = d.feed(bytes.data(), bytes.size());
  EXPECT_EQ(out, (std::vector<Command>{cmd(1), cmd(2), cmd(3)}));
}

TEST(StreamDecoder, OneByteAtATime) {
  CommandStreamDecoder d;
  const auto bytes = stream({1, 2});
  std::vector<Command> out;
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    const auto got = d.feed(&bytes[i], 1);
    out.insert(out.end(), got.begin(), got.end());
    EXPECT_LT(d.buffered(), kCommandWireSize);
  }
  EXPECT_EQ(out, (std::vector<Command>{cmd(1), cmd(2)}));
  EXPECT_EQ(d.buffered(), 0U);
}

TEST(StreamDecoder, EverySplitPointGivesTheSameCommands) {
  const auto bytes = stream({1, 2, 3});
  const std::vector<Command> want{cmd(1), cmd(2), cmd(3)};
  for (std::size_t cut = 0; cut <= bytes.size(); ++cut) {
    CommandStreamDecoder d;
    auto out = d.feed(bytes.data(), cut);
    const auto rest = d.feed(bytes.data() + cut, bytes.size() - cut);
    out.insert(out.end(), rest.begin(), rest.end());
    EXPECT_EQ(out, want) << "cut at " << cut;
    EXPECT_FALSE(d.broken());
  }
}

TEST(StreamDecoder, PartialFrameIsHeldNotReturned) {
  CommandStreamDecoder d;
  const auto bytes = stream({1});
  EXPECT_TRUE(d.feed(bytes.data(), 10).empty());
  EXPECT_EQ(d.buffered(), 10U);
  EXPECT_EQ(d.feed(bytes.data() + 10, bytes.size() - 10).size(), 1U);
}

TEST(StreamDecoder, ABadFrameBreaksTheStreamButKeepsEarlierCommands) {
  CommandStreamDecoder d;
  auto bytes = stream({1, 2, 3});
  bytes[kCommandWireSize] ^= 0xFF;  //corrupt the magic of the second frame
  const auto out = d.feed(bytes.data(), bytes.size());
  EXPECT_EQ(out, (std::vector<Command>{cmd(1)}));
  EXPECT_TRUE(d.broken());
}

TEST(StreamDecoder, ABrokenStreamStaysBrokenAndHoldsNothing) {
  CommandStreamDecoder d;
  std::vector<std::uint8_t> junk(kCommandWireSize, 0xAB);
  EXPECT_TRUE(d.feed(junk.data(), junk.size()).empty());
  ASSERT_TRUE(d.broken());
  const auto good = stream({1});
  EXPECT_TRUE(d.feed(good.data(), good.size()).empty());
  EXPECT_TRUE(d.broken());
  EXPECT_EQ(d.buffered(), 0U);
}
