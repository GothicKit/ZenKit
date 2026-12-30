// Copyright © 2021-2024 GothicKit Contributors.
// SPDX-License-Identifier: MIT
#include <zenkit/Archive.hh>
#include <zenkit/CutsceneLibrary.hh>
#include <zenkit/Error.hh>
#include <zenkit/SaveGame.hh>
#include <zenkit/Stream.hh>
#include <zenkit/World.hh>
#include <zenkit/vobs/Camera.hh>
#include <zenkit/vobs/Misc.hh>
#include <zenkit/vobs/Trigger.hh>
#include <zenkit/vobs/VirtualObject.hh>

#include <doctest/doctest.h>

#include <regex>

TEST_SUITE("ReadArchive") {
	TEST_CASE("ReadArchive.from(ASCII)") {
		zenkit::Logger::set_default(zenkit::LogLevel::DEBUG);

		auto in = zenkit::Read::from("./samples/ascii.zen");
		auto reader = zenkit::ReadArchive::from(in.get());

		zenkit::ArchiveObject obj;

		CHECK(reader->read_object_begin(obj));
		CHECK_FALSE(reader->read_object_begin(obj));

		CHECK_EQ(obj.object_name, "root_obj");
		CHECK_EQ(obj.class_name, "%");
		CHECK_EQ(obj.version, 21237);
		CHECK_EQ(obj.index, 1);

		CHECK_EQ(reader->read_string(), "a basic string");

		// This failure will skip the offending entry. I am not yet sure if this is the correct behavior
		// or if it should just revert to the beginning of the line to enable re-parsing it.
		REQUIRE_THROWS_AS(reader->read_string(), zenkit::ParserError);

		reader->skip_object(false);

		CHECK_EQ(reader->read_int(), 672);
		CHECK_EQ(reader->read_float(), 12.12421f);
		CHECK_EQ(reader->read_byte(), 255);
		CHECK_EQ(reader->read_word(), 32621);
		CHECK_EQ(reader->read_enum(), 6);
		CHECK(reader->read_bool());

		auto color = reader->read_color();
		CHECK_EQ(color.r, 1);
		CHECK_EQ(color.g, 2);
		CHECK_EQ(color.b, 3);
		CHECK_EQ(color.a, 255);

		auto vec3 = reader->read_vec3();
		CHECK_EQ(vec3.x, 50.0f);
		CHECK_EQ(vec3.y, 100.123f);
		CHECK_EQ(vec3.z, -150.0f);

		auto vec2 = reader->read_vec2();
		CHECK_EQ(vec2.x, 111.11f);
		CHECK_EQ(vec2.y, -12.99f);

		auto box0 = reader->read_bbox();
		CHECK_EQ(box0.min.x, 12.0f);
		CHECK_EQ(box0.min.y, 34.0f);
		CHECK_EQ(box0.min.z, 56.0f);
		CHECK_EQ(box0.max.x, 78.0f);
		CHECK_EQ(box0.max.y, 89.0f);
		CHECK_EQ(box0.max.z, 0.0f);

		auto mat3 = reader->read_mat3x3();
		CHECK_EQ(mat3[0][0], 0.994702816f);
		CHECK_EQ(mat3[1][0], 0.0f);
		CHECK_EQ(mat3[2][0], 0.102792539f);
		CHECK_EQ(mat3[0][1], 0.0f);
		CHECK_EQ(mat3[1][1], 1.0f);
		CHECK_EQ(mat3[2][1], 0.0f);
		CHECK_EQ(mat3[0][2], -0.102792539f);
		CHECK_EQ(mat3[1][2], 0.0f);
		CHECK_EQ(mat3[2][2], 0.994702816f);

		auto raw = reader->read_raw(4);
		CHECK_EQ(raw->read_ubyte(), 0xf2);
		CHECK_EQ(raw->read_ubyte(), 0x42);
		CHECK_EQ(raw->read_ubyte(), 0xa7);
		CHECK_EQ(raw->read_ubyte(), 0x10);

		CHECK(reader->read_object_begin(obj));
		CHECK_FALSE(reader->read_object_begin(obj));

		CHECK_EQ(obj.object_name, "child_obj");
		CHECK_EQ(obj.class_name, "test:class:name");
		CHECK_EQ(obj.version, 7323);
		CHECK_EQ(obj.index, 2);

		CHECK(reader->read_object_end());
		CHECK(reader->read_object_end());
		REQUIRE_THROWS_AS(reader->read_float(), zenkit::ParserError);
	}

	TEST_CASE("ReadArchive.open(BINARY)") {
		auto in = zenkit::Read::from("./samples/binary.zen");
		auto reader = zenkit::ReadArchive::from(in.get());
		CHECK_EQ(reader->read_string(), "DT_BOOKSHELF_V1_1");

		zenkit::ArchiveObject obj;
		CHECK(reader->read_object_begin(obj));

		CHECK_EQ(obj.object_name, "%");
		CHECK_EQ(obj.class_name, "zCMaterial");
		CHECK_EQ(obj.version, 17408);
		CHECK_EQ(obj.index, 0);

		CHECK_EQ(reader->read_string(), "DT_BOOKSHELF_V1_1");
		CHECK_EQ(reader->read_byte(), 0);

		auto color = reader->read_color();
		CHECK_EQ(color.r, 0x2A);
		CHECK_EQ(color.g, 0x23);
		CHECK_EQ(color.b, 0x19);
		CHECK_EQ(color.a, 0xFF);

		CHECK_EQ(reader->read_float(), 60.0f);
		CHECK_EQ(reader->read_string(), "MODIBOOKS01.TGA");
		CHECK_EQ(reader->read_string(), "256 256");
		CHECK_EQ(reader->read_float(), 0.0f);
	}

	TEST_CASE("ReadArchive.from(BINARY) with data starting with a line feed") {
		std::vector<std::byte> data;
		{
			auto w = zenkit::Write::to(&data);
			auto ar = zenkit::WriteArchive::to(w.get(), zenkit::ArchiveFormat::BINARY);
			ar->write_int("", 0x0D0A);
			ar->write_string("", "NW_WATER");
			ar->write_header();
		}

		auto r = zenkit::Read::from(&data);
		auto ar = zenkit::ReadArchive::from(r.get());
		CHECK_EQ(ar->read_int(), 0x0D0A);
		CHECK_EQ(ar->read_string(), "NW_WATER");
	}

	TEST_CASE("ReadArchive.open(BIN_SAFE)" * doctest::skip()) {
		// FIXME: Stub
	}
}

TEST_SUITE("WriteArchive") {
	static void check_header_date(zenkit::ArchiveFormat format) {
		std::vector<std::byte> data;
		{
			auto w = zenkit::Write::to(&data);
			auto ar = zenkit::WriteArchive::to(w.get(), format);
			ar->write_header();
		}

		auto r = zenkit::Read::from(&data);
		auto ar = zenkit::ReadArchive::from(r.get());
		CHECK_EQ(ar->get_header().format, format);

		// Gothic writes day and month without leading zeroes, e.g. "9.1.2002 08:05:03"
		static std::regex const date {R"([1-9]\d?\.[1-9]\d?\.\d{4} \d\d:\d\d:\d\d)"};
		CHECK_MESSAGE(std::regex_match(ar->get_header().date, date), ar->get_header().date);
	}

	TEST_CASE("WriteArchive.write_header(ASCII)") {
		check_header_date(zenkit::ArchiveFormat::ASCII);
	}

	TEST_CASE("WriteArchive.write_header(BINARY)") {
		check_header_date(zenkit::ArchiveFormat::BINARY);
	}

	TEST_CASE("WriteArchive.write_header(BIN_SAFE)") {
		check_header_date(zenkit::ArchiveFormat::BINSAFE);
	}
}

TEST_SUITE("Object") {
	template <typename T>
	static void check_class_version(uint16_t g1, uint16_t g2) {
		T obj {};
		CHECK_EQ(obj.get_version_identifier(zenkit::GameVersion::GOTHIC_1), g1);
		CHECK_EQ(obj.get_version_identifier(zenkit::GameVersion::GOTHIC_2), g2);
	}

	TEST_CASE("Object.get_version_identifier") {
		// Measured from original Gothic 1 and Gothic 2 save games.
		check_class_version<zenkit::VNpc>(52224, 29697);
		check_class_version<zenkit::VNpc::Talent>(0, 64513);
		check_class_version<zenkit::AiHuman>(0, 36865);
		check_class_version<zenkit::CutscenePlayer>(36865, 36865);
		check_class_version<zenkit::VCutsceneCamera>(30720, 12289);
		check_class_version<zenkit::VCameraTrajectoryFrame>(34560, 9218);
		check_class_version<zenkit::VEarthquake>(52224, 20483);
		check_class_version<zenkit::VParticleEffectController>(12289, 20483);
		check_class_version<zenkit::VTriggerList>(59776, 45570);
		check_class_version<zenkit::VTriggerUntouch>(193, 33026);
		check_class_version<zenkit::VTriggerWorldStart>(52224, 20483);
		check_class_version<zenkit::VisualDecal>(0, 53505);
		check_class_version<zenkit::VisualMultiResolutionMesh>(0, 53505);
		check_class_version<zenkit::SkyController>(52417, 52417);
		check_class_version<zenkit::CutsceneContext>(3073, 3073);
		check_class_version<zenkit::CutsceneProps>(17408, 17408);
		check_class_version<zenkit::CutsceneManager>(36865, 36865);
	}
}
