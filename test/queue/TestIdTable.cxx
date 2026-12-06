// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "queue/IdTable.hxx"

#include <doctest/doctest.h>

TEST_CASE("[queue] IdTable: insert, look up, erase")
{
	IdTable table{16};

	/* 0 is not a valid id */
	CHECK_EQ(table.IdToPosition(0), -1);
	CHECK_EQ(table.IdToPosition(1), -1);

	const unsigned id = table.Insert(0);
	CHECK_GT(id, 0u);
	CHECK_EQ(table.IdToPosition(id), 0);
	CHECK_EQ(table.IdToPosition(0), -1);

	table.Erase(id);
	CHECK_EQ(table.IdToPosition(id), -1);
	CHECK_EQ(table.IdToPosition(0), -1);
}
