// Copyright © 2022-2023 GothicKit Contributors.
// SPDX-License-Identifier: MIT
#include <doctest/doctest.h>
#include <zenkit/SaveGame.hh>
#include <zenkit/World.hh>
#include <zenkit/vobs/Misc.hh>

#include <algorithm>
#include <cmath>

// Finds a VOB by its visual and position.x, searching children too. Trees, grass and ropes have no
// VOB name and the same visual is placed many times, so visual and position are what identify one.
// A tolerance of 1 unit absorbs float rounding; for the VOBs checked below x alone is unique.
static std::shared_ptr<zenkit::VirtualObject>
find_vob(std::vector<std::shared_ptr<zenkit::VirtualObject>> const& vobs, std::string_view visual, float x) {
	for (auto& vob : vobs) {
		if (vob->visual && vob->visual->name == visual && std::abs(vob->position.x - x) < 1) return vob;
		if (auto child = find_vob(vob->children, visual, x)) return child;
	}
	return nullptr;
}

TEST_SUITE("SaveGame") {
	TEST_CASE("SaveGame.load(GOTHIC1)") {
		zenkit::SaveGame save {zenkit::GameVersion::GOTHIC_1};
		save.load("./samples/G1/Save");

		CHECK_EQ(save.metadata.title, "sds");
		CHECK_EQ(save.metadata.world, "WORLD");
		CHECK_EQ(save.metadata.time_day, 0);
		CHECK_EQ(save.metadata.time_hour, 8);
		CHECK_EQ(save.metadata.time_minute, 6);
		CHECK_EQ(save.metadata.save_date, "24.12.2022 - 21:36");
		CHECK_EQ(save.metadata.version_major, 1);
		CHECK_EQ(save.metadata.version_minor, 87);
		CHECK_EQ(save.metadata.play_time_seconds, 49);

		CHECK_EQ(save.state.day, 0);
		CHECK_EQ(save.state.hour, 8);
		CHECK_EQ(save.state.minute, 6);

		CHECK_EQ(save.state.guild_count, 42);
		CHECK_EQ(save.state.guild_attitudes.size(), 42 * 42);

		// Try to parse the world data.
		auto wld = save.load_world();

		// TODO: Add more checks
	}

	TEST_CASE("SaveGame.load(GOTHIC1,BINARY)") {
		zenkit::SaveGame save {zenkit::GameVersion::GOTHIC_1};
		save.load("./samples/G1/SaveFast");

		CHECK_EQ(save.metadata.title, "sds_fast");
		CHECK_EQ(save.metadata.world, "WORLD");
		CHECK_EQ(save.metadata.time_day, 0);
		CHECK_EQ(save.metadata.time_hour, 8);
		CHECK_EQ(save.metadata.time_minute, 6);
		CHECK_EQ(save.metadata.save_date, "28.12.2022 - 19:32");
		CHECK_EQ(save.metadata.version_major, 1);
		CHECK_EQ(save.metadata.version_minor, 87);
		CHECK_EQ(save.metadata.play_time_seconds, 60);

		CHECK_EQ(save.state.day, 0);
		CHECK_EQ(save.state.hour, 8);
		CHECK_EQ(save.state.minute, 6);

		// Try to parse the world data.
		auto wld = save.load_world();

		// TODO: Add more checks
	}

	TEST_CASE("SaveGame.load(GOTHIC2)") {
		zenkit::Logger::set_default(zenkit::LogLevel::DEBUG);
		zenkit::SaveGame save {zenkit::GameVersion::GOTHIC_2};
		save.load("./samples/G2/Save");

		CHECK_EQ(save.metadata.title, "uwuowo");
		CHECK_EQ(save.metadata.world, "NEWWORLD");
		CHECK_EQ(save.metadata.time_day, 0);
		CHECK_EQ(save.metadata.time_hour, 12);
		CHECK_EQ(save.metadata.time_minute, 28);
		CHECK_EQ(save.metadata.save_date, "28.12.2022 - 18:26");
		CHECK_EQ(save.metadata.version_major, 2);
		CHECK_EQ(save.metadata.version_minor, 6);
		CHECK_EQ(save.metadata.play_time_seconds, 1277);
		CHECK_EQ(save.metadata.version_point, 0);
		CHECK_EQ(save.metadata.version_int, 0);
		CHECK_EQ(save.metadata.version_app_name, "Gothic II - 2.6 (fix)");

		CHECK_EQ(save.state.day, 0);
		CHECK_EQ(save.state.hour, 12);
		CHECK_EQ(save.state.minute, 28);

		CHECK_EQ(save.state.guild_count, 66);
		CHECK_EQ(save.state.guild_attitudes.size(), 66 * 66);
		CHECK_EQ(save.state.guild_attitudes[9 * 66 + 0], 0);
		CHECK_EQ(save.state.guild_attitudes[9 * 66 + 9], 3);
		CHECK_EQ(save.state.guild_attitudes[65 * 66 + 65], 3);

		auto wld = save.load_world();

		// Packed VOBs as written by Gothic 2 (bit1: anim mode 8-9, bias 10-14, ambient 15)
		auto tree = find_vob(wld->world_vobs, "NW_NATURE_TANNE_75P.3DS", 46839.53f);
		REQUIRE(tree);
		CHECK_EQ(tree->anim_mode, zenkit::AnimationType::WIND);
		CHECK_EQ(tree->bias, 0);
		CHECK_FALSE(tree->ambient);
		auto grass = find_vob(wld->world_vobs, "NW_NATURE_GRASSGROUP_01.3DS", 25806.35f);
		REQUIRE(grass);
		CHECK_EQ(grass->anim_mode, zenkit::AnimationType::WIND_ALT);
		CHECK_EQ(grass->bias, 0);
		CHECK_FALSE(grass->ambient);
		auto rope = find_vob(wld->world_vobs, "NW_HARBOUR_ROPE_01.3DS", -10093.40f);
		REQUIRE(rope);
		CHECK_EQ(rope->anim_mode, zenkit::AnimationType::NONE);
		CHECK_EQ(rope->bias, 0);
		CHECK(rope->ambient);
		auto carpet = find_vob(wld->world_vobs, "NW_CITY_CARPET_01.3DS", 30082.00f);
		REQUIRE(carpet);
		CHECK_EQ(carpet->anim_mode, zenkit::AnimationType::NONE);
		CHECK_EQ(carpet->bias, 1);
		CHECK_FALSE(carpet->ambient);

		// Gothic 2 stores the packed inventory as one string.
		for (auto& npc : wld->npcs) {
			CHECK_EQ(npc->packed[0].find(';'), std::string::npos);
			for (auto i = 1u; i < zenkit::VNpc::packed_count; ++i) {
				CHECK_EQ(npc->packed[i], "");
			}
		}
		auto npc = std::find_if(wld->npcs.begin(), wld->npcs.end(), [](auto& n) {
			return n->npc_instance == "PAL_232_RITTER";
		});
		REQUIRE_NE(npc, wld->npcs.end());
		CHECK_EQ((*npc)->packed[0],
		         "ITPL_HEALTH_HERB_03:1,ITMI_GOLD:46,ITMI_PITCH:1,ITMI_ROCKCRYSTAL:1,ITMI_SILVERRING:1");
	}

	TEST_CASE("SaveGame.save(GOTHIC2)") {
		zenkit::SaveGame save {zenkit::GameVersion::GOTHIC_2};
		save.load("./samples/G2/Save");
		REQUIRE_GT(save.state.symbols[0].values.size(), 1);

		std::vector<std::byte> data;
		auto w = zenkit::Write::to(&data);
		auto ar = zenkit::WriteArchive::to(w.get(), zenkit::ArchiveFormat::ASCII);
		save.state.save(*ar, zenkit::GameVersion::GOTHIC_2);

		std::string text {reinterpret_cast<char const*>(data.data()), data.size()};
		CHECK_NE(text.find("symValue0_0"), std::string::npos);
		CHECK_NE(text.find("symValue0_1"), std::string::npos);
	}

	TEST_CASE("SaveGame.load(GOTHIC2,BINARY)") {
		zenkit::SaveGame save {zenkit::GameVersion::GOTHIC_2};
		save.load("./samples/G2/SaveFast");

		CHECK_EQ(save.metadata.title, "inminevalley");
		CHECK_EQ(save.metadata.world, "OLDWORLD");
		CHECK_EQ(save.metadata.time_day, 0);
		CHECK_EQ(save.metadata.time_hour, 0);
		CHECK_EQ(save.metadata.time_minute, 0);
		CHECK_EQ(save.metadata.save_date, "3.10.2022 - 11:15");
		CHECK_EQ(save.metadata.version_major, 2);
		CHECK_EQ(save.metadata.version_minor, 6);
		CHECK_EQ(save.metadata.play_time_seconds, 433);
		CHECK_EQ(save.metadata.version_point, 0);
		CHECK_EQ(save.metadata.version_int, 0);
		CHECK_EQ(save.metadata.version_app_name, "Gothic II - 2.6 (fix)");

		CHECK_EQ(save.state.day, 0);
		CHECK_EQ(save.state.hour, 0);
		CHECK_EQ(save.state.minute, 0);

		auto wld = save.load_world();
		// TODO: Add more checks
	}
}
