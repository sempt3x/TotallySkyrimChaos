#pragma once

#include <mutex>
#include <random>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Chaos
{
	enum class VoteNumberMode { kFixed, kAlternating, kRandom };

	// Collects chat votes for the current round. Chat messages arrive on the network thread,
	// rounds are opened and evaluated on the game's main thread.
	class VoteBox
	{
	public:
		struct Tally
		{
			bool             open{ false };
			std::vector<int> numbers;  // chat number for each option
			std::vector<int> counts;  // one per option
			int              total{ 0 };
		};

		static VoteBox& Get();

		// Returns the numbers to announce in chat, in option order.
		std::vector<int> Open(std::size_t a_optionCount, int a_groupSize, VoteNumberMode a_mode, std::mt19937& a_rng);
		void  Close();
		void  Submit(std::string_view a_user, std::string_view a_message);
		Tally GetTally() const;

	private:
		mutable std::mutex                           _lock;
		bool                                         _open{ false };
		std::vector<int>                             _numbers;  // retained across Close to avoid late votes
		std::vector<int>                             _counts;
		std::unordered_map<std::string, std::size_t> _votes;  // user -> option (a new message changes the vote)
	};
}
