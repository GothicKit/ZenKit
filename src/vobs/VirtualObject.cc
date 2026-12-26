// Copyright © 2022-2023 GothicKit Contributors.
// SPDX-License-Identifier: MIT
#include "zenkit/vobs/VirtualObject.hh"
#include "zenkit/Archive.hh"
#include "zenkit/CutsceneLibrary.hh"
#include "zenkit/vobs/Misc.hh"

#include <unordered_map>

namespace zenkit {
	static std::shared_ptr<Visual> const DEFAULT_VISUAL = std::make_shared<Visual>();
	static bool pack = true;

	/// \brief A mapping of archive class names to visual_type values.
	static std::unordered_map<ObjectType, VisualType> visual_type_map = {
	    {ObjectType::zCDecal, VisualType::DECAL},
	    {ObjectType::zCMesh, VisualType::MESH},
	    {ObjectType::zCProgMeshProto, VisualType::MULTI_RESOLUTION_MESH},
	    {ObjectType::zCParticleFX, VisualType::PARTICLE_EFFECT},
	    {ObjectType::zCModel, VisualType::MODEL},
	    {ObjectType::zCAICamera, VisualType::AI_CAMERA},
	    {ObjectType::zCMorphMesh, VisualType::MORPH_MESH},
	};

	VisualDecal VisualDecal::parse(ReadArchive& in, GameVersion version) {
		VisualDecal dc {};
		dc.load(in, version);
		return dc;
	}

	void VisualDecal::load(ReadArchive& r, GameVersion version) {
		this->name = r.read_string();                                 // name
		this->dimension = r.read_vec2();                              // decalDim
		this->offset = r.read_vec2();                                 // decalOffset
		this->two_sided = r.read_bool();                              // decal2Sided
		this->alpha_func = static_cast<AlphaFunction>(r.read_enum()); // decalAlphaFunc
		this->texture_anim_fps = r.read_float();                      // decalTexAniFPS

		if (version == GameVersion::GOTHIC_2) {
			this->alpha_weight = r.read_byte();    // decalAlphaWeight
			this->ignore_daylight = r.read_bool(); // ignoreDayLight
		}
	}

	void VisualDecal::save(WriteArchive& w, GameVersion version) const {
		Visual::save(w, version);

		w.write_string("name", this->name);
		w.write_vec2("decalDim", this->dimension);
		w.write_vec2("decalOffset", this->offset);
		w.write_bool("decal2Sided", this->two_sided);
		w.write_enum("decalAlphaFunc", static_cast<std::uint32_t>(this->alpha_func));
		w.write_float("decalTexAniFPS", this->texture_anim_fps);

		if (version == GameVersion::GOTHIC_2) {
			w.write_byte("decalAlphaWeight", this->alpha_weight);
			w.write_bool("ignoreDayLight", this->ignore_daylight);
		}
	}

	uint16_t VisualDecal::get_version_identifier(GameVersion game) const {
		return game == GameVersion::GOTHIC_1 ? 0 : 53505;
	}

	uint16_t VisualMultiResolutionMesh::get_version_identifier(GameVersion game) const {
		return game == GameVersion::GOTHIC_1 ? 0 : 53505;
	}

	void VirtualObject::parse(VirtualObject& obj, ReadArchive& in, GameVersion version) {
		obj.load(in, version);
	}

	void VirtualObject::load(ReadArchive& r, GameVersion version) {
		Object::load(r, version);

		auto packed = r.read_int() != 0; // pack
		bool has_visual_object = true;
		bool has_ai_object = true;
		bool has_event_manager_object = false;

		if (packed) {
			auto bin = r.read_raw(version == GameVersion::GOTHIC_1 ? 74 : 83); // dataRaw

			this->bbox.load(bin.get());
			this->position = bin->read_vec3();
			this->rotation = bin->read_mat3();

			std::uint8_t bit0 = bin->read_ubyte();
			std::uint16_t bit1;

			if (version == GameVersion::GOTHIC_1) {
				bit1 = bin->read_ubyte();
			} else {
				bit1 = bin->read_ushort();
			}

			this->show_visual = static_cast<bool>((bit0 & 0b00000001) >> 0);
			this->sprite_camera_facing_mode = static_cast<SpriteAlignment>((bit0 & 0b00000110) >> 1);
			this->cd_static = static_cast<bool>((bit0 & 0b00001000) >> 3);
			this->cd_dynamic = static_cast<bool>((bit0 & 0b00010000) >> 4);
			this->vob_static = static_cast<bool>((bit0 & 0b00100000) >> 5);
			this->dynamic_shadows = static_cast<ShadowType>((bit0 & 0b11000000) >> 6);

			bool has_preset_name = static_cast<bool>((bit1 & 0b000000000000001u) >> 0u);
			bool has_vob_name = static_cast<bool>((bit1 & 0b000000000000010u) >> 1u);
			bool has_visual_name = static_cast<bool>((bit1 & 0b000000000000100u) >> 2u);
			has_visual_object = static_cast<bool>((bit1 & 0b000000000001000u) >> 3u);
			has_ai_object = static_cast<bool>((bit1 & 0b000000000010000u) >> 4u);

			// Quirk: bit 5 of this bitfield specifies whether an event manger object is
			// present but this is only relevant in save-games.
			has_event_manager_object = static_cast<bool>((bit1 & 0b000000000100000u) >> 5u) && r.is_save_game();

			this->physics_enabled = static_cast<bool>((bit1 & 0b000000001000000u) >> 6u);

			if (version == GameVersion::GOTHIC_2) {
				// Bit 7 is unused (Gothic leaves uninitialized memory there).
				this->anim_mode = static_cast<AnimationType>((bit1 & 0b0000001100000000u) >> 8u);
				this->bias = static_cast<std::int32_t>((bit1 & 0b0111110000000000u) >> 10u);
				this->ambient = static_cast<bool>((bit1 & 0b1000000000000000u) >> 15u);

				this->anim_strength = bin->read_float();
				this->far_clip_scale = bin->read_float();
			}

			if (has_preset_name) {
				this->preset_name = r.read_string(); // presetName
			}

			if (has_vob_name) {
				this->vob_name = r.read_string(); // vobName
			}

			if (has_visual_name) {
				this->visual_name = r.read_string(); // visual
			}
		} else {
			this->preset_name = r.read_string();
			this->bbox = r.read_bbox(); // bbox3DWS

			this->rotation = r.read_mat3x3(); // trafoOSToWSRot
			this->position = r.read_vec3();   // trafoOSToWSPos

			this->vob_name = r.read_string();                                              // vobName
			this->visual_name = r.read_string();                                           // visual
			this->show_visual = r.read_bool();                                             // showVisual
			this->sprite_camera_facing_mode = static_cast<SpriteAlignment>(r.read_enum()); // visualCamAlign

			if (version == GameVersion::GOTHIC_1) {
				this->cd_static = r.read_bool();                                // cdStatic
				this->cd_dynamic = r.read_bool();                               // cdDyn
				this->vob_static = r.read_bool();                               // staticVob
				this->dynamic_shadows = static_cast<ShadowType>(r.read_enum()); // dynShadow
			} else {
				this->anim_mode = static_cast<AnimationType>(r.read_enum());    // visualAniMode
				this->anim_strength = r.read_float();                           // visualAniModeStrength
				this->far_clip_scale = r.read_float();                          // vobFarClipZScale
				this->cd_static = r.read_bool();                                // cdStatic
				this->cd_dynamic = r.read_bool();                               // cdDyn
				this->vob_static = r.read_bool();                               // staticVob
				this->dynamic_shadows = static_cast<ShadowType>(r.read_enum()); // dynShadow
				this->bias = r.read_int();                                      // zbias
				this->ambient = r.read_bool();                                  // isAmbient
			}
		}

		if (has_visual_object) {
			this->visual = std::dynamic_pointer_cast<Visual>(r.read_object(version));

			if (visual != nullptr) {
				auto it = visual_type_map.find(visual->get_object_type());
				if (it == visual_type_map.end()) {
					this->associated_visual_type = VisualType::UNKNOWN;
				} else {
					this->associated_visual_type = it->second;
				}

				this->visual->name = visual_name;
				this->visual->type = it->second;
				if (this->visual->type == VisualType::DECAL) {
					this->visual_decal.emplace(*reinterpret_cast<VisualDecal*>(this->visual.get()));
				}
			} else {
				this->visual = DEFAULT_VISUAL;
			}
		} else {
			this->visual = DEFAULT_VISUAL;
		}

		if (has_ai_object) {
			// NOTE(lmichaelis): The NDK does not seem to support `reinterpret_pointer_cast`.
			auto obj = r.read_object(version);
			this->ai = std::shared_ptr<Ai>(obj, reinterpret_cast<Ai*>(obj.get()));
		}

		if (has_event_manager_object) {
			this->event_manager = r.read_object<EventManager>(version);
		}

		if (r.is_save_game()) {
			// save-games contain two extra values for each VOb
			// TODO: These are technically from oCVob!
			this->sleep_mode = r.read_byte();     // sleepMode
			this->next_on_timer = r.read_float(); // nextOnTimer

			if (this->physics_enabled) {
				this->rigid_body.emplace().load(r, version);
			}
		}
	}

	void VirtualObject::save(WriteArchive& w, GameVersion version) const {
		Object::save(w, version);

		if (pack) {
			w.write_int("pack", 1);
			std::vector<std::byte> packed;
			auto pw = Write::to(&packed);

			this->bbox.save(pw.get());
			pw->write_vec3(this->position);
			pw->write_mat3(this->rotation);

			std::uint8_t bit0 = 0;

			bit0 |= this->show_visual << 0;
			bit0 |= (static_cast<uint8_t>(this->sprite_camera_facing_mode) & 3) << 1;
			bit0 |= this->cd_static << 3;
			bit0 |= this->cd_dynamic << 4;
			bit0 |= this->vob_static << 5;
			bit0 |= (static_cast<uint8_t>(this->dynamic_shadows) & 3) << 6;

			pw->write_ubyte(bit0);

			std::uint16_t bit1 = 0;
			bit1 |= !preset_name.empty() << 0u;
			bit1 |= !vob_name.empty() << 1u;
			bit1 |= (this->visual && !this->visual->name.empty()) << 2u;
			bit1 |= (!!this->visual && this->visual->type != VisualType::UNKNOWN) << 3u;
			bit1 |= (!!this->ai) << 4u;
			bit1 |= (!!this->event_manager) << 5u;

			// Gothic 1 does not store rigid-body information.
			if (version == GameVersion::GOTHIC_1) {
				bit1 |= this->physics_enabled << 6u;
			} else {
				bit1 |= (this->physics_enabled && this->rigid_body) << 6u;
			}

			if (version == GameVersion::GOTHIC_2) {
				// Bit 7 is unused and written as 0.
				bit1 |= (static_cast<uint8_t>(this->anim_mode) & 0b11) << 8u;
				bit1 |= (static_cast<uint8_t>(this->bias) & 0b11111) << 10u;
				bit1 |= this->ambient << 15u;

				pw->write_ushort(bit1);
				pw->write_float(this->anim_strength);
				pw->write_float(this->far_clip_scale);
			} else {
				pw->write_ubyte(bit1 & 0xFF);
			}

			w.write_raw("dataRaw", packed);
		} else {
			w.write_int("pack", 0);
			w.write_string("presetName", this->preset_name);
			w.write_bbox("bbox3DWS", this->bbox);
			w.write_mat3x3("trafoOSToWSRot", this->rotation);
			w.write_vec3("trafoOSToWSPos", this->position);
			w.write_string("vobName", this->vob_name);
			w.write_string("visual", this->visual_name);
			w.write_bool("showVisual", this->show_visual);
			w.write_enum("visualCamAlign", static_cast<int>(this->sprite_camera_facing_mode));

			if (version == GameVersion::GOTHIC_1) {
				w.write_bool("cdStatic", this->cd_static);
				w.write_bool("cdDyn", this->cd_dynamic);
				w.write_bool("staticVob", this->vob_static);
				w.write_enum("dynShadow", static_cast<int>(this->dynamic_shadows));
			} else {
				w.write_enum("visualAniMode", static_cast<int>(this->anim_mode));
				w.write_float("visualAniModeStrength", this->anim_strength);
				w.write_float("vobFarClipZScale", this->far_clip_scale);
				w.write_bool("cdStatic", this->cd_static);
				w.write_bool("cdDyn", this->cd_dynamic);
				w.write_bool("staticVob", this->vob_static);
				w.write_enum("dynShadow", static_cast<int>(this->dynamic_shadows));
				w.write_int("zbias", this->bias);
				w.write_bool("isAmbient", this->ambient);
			}
		}

		if (!this->preset_name.empty()) {
			w.write_string("presetName", this->preset_name);
		}

		if (!this->vob_name.empty()) {
			w.write_string("vobName", this->vob_name);
		}

		if (this->visual && !this->visual->name.empty()) {
			w.write_string("visual", this->visual->name);
		}

		if (this->visual && this->visual->type != VisualType::UNKNOWN) {
			w.write_object("visual", this->visual, version);
		}

		if (this->ai) {
			w.write_object("ai", this->ai, version);
		}

		if (this->event_manager) {
			w.write_object(this->event_manager, version);
		}

		if (w.is_save_game()) {
			w.write_byte("sleepMode", this->sleep_mode);
			w.write_float("nextOnTimer", this->next_on_timer);

			// Gothic 1 does not store rigid-body information.
			if (this->physics_enabled && this->rigid_body) {
				this->rigid_body->save(w, version);
			}
		}
	}

	uint16_t VirtualObject::get_version_identifier(GameVersion game) const {
		return game == GameVersion::GOTHIC_1 ? 12289 : 52224;
	}

	void VirtualObject::enable_packed_save(bool enable) {
		pack = enable;
	}

	void RigidBody::load(ReadArchive& r, GameVersion) {
		this->vel = r.read_vec3();             // vel
		this->mode = r.read_byte();            // mode
		this->gravity_enabled = r.read_bool(); // gravOn
		this->gravity_scale = r.read_float();  // gravScale
		this->slide_direction = r.read_vec3(); // slideDir
	}

	void RigidBody::save(WriteArchive& w, GameVersion) const {
		w.write_vec3("vel", this->vel);
		w.write_byte("mode", this->mode);
		w.write_bool("gravOn", this->gravity_enabled);
		w.write_float("gravScale", this->gravity_scale);
		w.write_vec3("slideDir", this->slide_direction);
	}

	void EventManager::load(ReadArchive& r, GameVersion version) {
		this->cleared = r.read_bool();
		this->active = r.read_bool();
		this->cutscene = r.read_object<CutsceneContext>(version);
	}

	void EventManager::save(WriteArchive& w, GameVersion version) const {
		w.write_bool("cleared", this->cleared);
		w.write_bool("active", this->active);
		w.write_object("emCutscene", this->cutscene.lock(), version);
	}

	void AiHuman::load(ReadArchive& r, GameVersion version) {
		water_level = r.read_int();    // waterLevel
		floor_y = r.read_float();      // floorY
		water_y = r.read_float();      // waterY
		ceil_y = r.read_float();       // ceilY
		feet_y = r.read_float();       // feetY
		head_y = r.read_float();       // headY
		fall_dist_y = r.read_float();  // fallDistY
		fall_start_y = r.read_float(); // fallStartY

		npc = r.read_object<VNpc>(version); // aiNpc

		walk_mode = r.read_int();      // walkMode
		weapon_mode = r.read_int();    // weaponMode
		wmode_ast = r.read_int();      // wmodeLast
		wmode_select = r.read_int();   // wmodeSelect
		change_weapon = r.read_bool(); // changeWeapon
		action_mode = r.read_int();    // actionMode
	}

	void AiHuman::save(WriteArchive& w, GameVersion version) const {
		w.write_int("waterLevel", this->water_level);
		w.write_float("floorY", this->floor_y);
		w.write_float("waterY", this->water_y);
		w.write_float("ceilY", this->ceil_y);
		w.write_float("feetY", this->feet_y);
		w.write_float("headY", this->head_y);
		w.write_float("fallDistY", this->fall_dist_y);
		w.write_float("fallStartY", this->fall_start_y);

		w.write_object("aiNpc", this->npc.lock(), version);

		w.write_int("walkMode", this->walk_mode);
		w.write_int("weaponMode", this->weapon_mode);
		w.write_int("wmodeLast", this->wmode_ast);
		w.write_int("wmodeSelect", this->wmode_select);
		w.write_bool("changeWeapon", this->change_weapon);
		w.write_int("actionMode", this->action_mode);
	}

	uint16_t AiHuman::get_version_identifier(GameVersion game) const {
		return game == GameVersion::GOTHIC_1 ? 0 : 36865;
	}

	void AiMove::load(ReadArchive& r, GameVersion version) {
		// NOTE(lmichaelis): The NDK does not seem to support `reinterpret_pointer_cast`.
		auto obj = r.read_object(version);
		vob = std::shared_ptr<VirtualObject>(obj, reinterpret_cast<VirtualObject*>(obj.get())); // vob
		owner = r.read_object<VNpc>(version);                                                   // owner
	}

	void AiMove::save(WriteArchive& w, GameVersion version) const {
		Ai::save(w, version);

		w.write_object("vob", this->vob.lock(), version);
		w.write_object("owner", this->owner.lock(), version);
	}
} // namespace zenkit
