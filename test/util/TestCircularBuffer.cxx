/*
 * Unit tests for class CircularBuffer.
 */

#include "util/CircularBuffer.hxx"

#include <doctest/doctest.h>

#include <cstddef>

TEST_CASE("CircularBuffer: capacity and wrap-around bookkeeping")
{
	constexpr size_t N = 8;
	int data[N];
	CircularBuffer<int> buffer{data};

	CHECK(buffer.GetCapacity() == N);

	/* '.' = empty; 'O' = occupied; 'X' = blocked */

	/* checks on empty buffer */
	/* [.......X] */
	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK(buffer.GetSize() == size_t(0));
	CHECK(buffer.GetSpace() == size_t(7));
	CHECK(buffer.Read().empty());
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[0]);
	CHECK(buffer.Write().size() == size_t(7));

	/* append one element */
	/* [O......X] */
	buffer.Append(1);
	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(1));
	CHECK(buffer.GetSpace() == size_t(6));
	CHECK(buffer.Read().size() == size_t(1));
	CHECK(buffer.Read().data() == &data[0]);
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[1]);
	CHECK(buffer.Write().size() == size_t(6));

	/* append 6 elements, buffer is now full */
	/* [OOOOOOOX] */
	buffer.Append(6);
	CHECK_FALSE(buffer.empty());
	CHECK(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(7));
	CHECK(buffer.GetSpace() == size_t(0));
	CHECK(buffer.Read().size() == size_t(7));
	CHECK(buffer.Read().data() == &data[0]);
	CHECK(buffer.Write().empty());

	/* consume [0]; can append one at [7] */
	/* [XOOOOOO.] */
	buffer.Consume(1);
	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(6));
	CHECK(buffer.GetSpace() == size_t(1));
	CHECK(buffer.Read().size() == size_t(6));
	CHECK(buffer.Read().data() == &data[1]);
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[7]);
	CHECK(buffer.Write().size() == size_t(1));

	/* append one element; [0] is still empty but cannot
	   be written to because head==1 */
	/* [XOOOOOOO] */
	buffer.Append(1);
	CHECK_FALSE(buffer.empty());
	CHECK(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(7));
	CHECK(buffer.GetSpace() == size_t(0));
	CHECK(buffer.Read().size() == size_t(7));
	CHECK(buffer.Read().data() == &data[1]);
	CHECK(buffer.Write().empty());

	/* consume [1..3]; can append [0..2] */
	/* [...XOOOO] */
	buffer.Consume(3);
	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(4));
	CHECK(buffer.GetSpace() == size_t(3));
	CHECK(buffer.Read().size() == size_t(4));
	CHECK(buffer.Read().data() == &data[4]);
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[0]);
	CHECK(buffer.Write().size() == size_t(3));

	/* append [0..1] */
	/* [OO.XOOOO] */
	buffer.Append(2);
	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(6));
	CHECK(buffer.GetSpace() == size_t(1));
	CHECK(buffer.Read().size() == size_t(4));
	CHECK(buffer.Read().data() == &data[4]);
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[2]);
	CHECK(buffer.Write().size() == size_t(1));

	/* append [2] */
	/* [OOOXOOOO] */
	buffer.Append(1);
	CHECK_FALSE(buffer.empty());
	CHECK(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(7));
	CHECK(buffer.GetSpace() == size_t(0));
	CHECK(buffer.Read().size() == size_t(4));
	CHECK(buffer.Read().data() == &data[4]);
	CHECK(buffer.Write().empty());

	/* consume [4..7] */
	/* [OOO....X] */
	buffer.Consume(4);
	CHECK_FALSE(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK_FALSE(buffer.Read().empty());
	CHECK(buffer.GetSize() == size_t(3));
	CHECK(buffer.GetSpace() == size_t(4));
	CHECK(buffer.Read().size() == size_t(3));
	CHECK(buffer.Read().data() == &data[0]);
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[3]);
	CHECK(buffer.Write().size() == size_t(4));

	/* consume [0..2]; after that, we can only write 5,
	   because the CircularBuffer class doesn't have
	   special code to rewind/reset an empty buffer */
	/* [..X.....] */
	buffer.Consume(3);
	CHECK(buffer.empty());
	CHECK_FALSE(buffer.IsFull());
	CHECK(buffer.GetSize() == size_t(0));
	CHECK(buffer.GetSpace() == size_t(7));
	CHECK(buffer.Read().empty());
	CHECK_FALSE(buffer.Write().empty());
	CHECK(buffer.Write().data() == &data[3]);
	CHECK(buffer.Write().size() == size_t(5));
}
