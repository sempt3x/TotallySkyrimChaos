#pragma once

namespace Chaos
{
	enum class Duration
	{
		kInstant,  // happens once, stays in the list for a few seconds
		kShort,    // Config::shortDuration (GTA: 30 s)
		kNormal,   // Config::timedDuration (GTA: 90 s)
		kCustom    // EffectInfo::customSeconds
	};

	struct EffectInfo
	{
		std::string_view id;      // stable key, used in the INI
		std::string_view name;    // shown in the HUD and chat (UTF-8), German
		std::string_view nameEn;  // the same in English
		Duration         duration{ Duration::kInstant };
		float            customSeconds{ 0.0f };
		std::string_view group{};  // effects of the same group never run at the same time
		int              defaultWeight{ 10 };
	};

	// Values an effect stores in the SKSE co-save so a lasting change can be undone after loading.
	using SaveData = std::vector<std::uint32_t>;

	class Effect
	{
	public:
		explicit Effect(const EffectInfo& a_info) :
			_info(a_info)
		{}
		virtual ~Effect() = default;

		Effect(const Effect&) = delete;
		Effect& operator=(const Effect&) = delete;

		[[nodiscard]] const EffectInfo& Info() const noexcept { return _info; }
		[[nodiscard]] std::string_view  Name() const;  // in the language picked by sLanguage
		[[nodiscard]] bool              IsTimed() const noexcept { return _info.duration != Duration::kInstant; }

		int weight{ 0 };

		// All callbacks run on the game's main thread.
		[[nodiscard]] virtual bool CanStart() { return true; }
		virtual void               Start() = 0;
		virtual void               Tick([[maybe_unused]] float a_delta) {}
		virtual void               Stop() {}

		// Timed effects with lasting changes (actor values, scale, spawned clones, ...):
		// WriteSaveData() is called when the game is saved while the effect runs.
		// After loading that save, RestoreAfterLoad() undoes the change.
		[[nodiscard]] virtual bool HasSaveData() const { return false; }
		virtual void               WriteSaveData([[maybe_unused]] SaveData& a_out) const {}
		virtual void               RestoreAfterLoad([[maybe_unused]] const SaveData& a_data) {}

	private:
		EffectInfo _info;
	};

	using EffectList = std::vector<std::unique_ptr<Effect>>;

	// Effects/*.cpp
	void AddSpawnEffects(EffectList& a_list);
	void AddPlayerEffects(EffectList& a_list);
	void AddWorldEffects(EffectList& a_list);

	inline EffectList CreateAllEffects()
	{
		EffectList list;
		AddSpawnEffects(list);
		AddPlayerEffects(list);
		AddWorldEffects(list);
		return list;
	}

	inline std::uint32_t PackFloat(float a_value) { return std::bit_cast<std::uint32_t>(a_value); }
	inline float         UnpackFloat(std::uint32_t a_value) { return std::bit_cast<float>(a_value); }
}
