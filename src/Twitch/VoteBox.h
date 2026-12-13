#pragma once

namespace Chaos
{
	// Collects chat votes for the current round. Chat messages arrive on the network thread,
	// rounds are opened and evaluated on the game's main thread.
	class VoteBox
	{
	public:
		struct Tally
		{
			bool             open{ false };
			int              firstNumber{ 1 };
			std::vector<int> counts;  // one per option
			int              total{ 0 };
		};

		static VoteBox& Get();

		void  Open(std::size_t a_optionCount, int a_firstNumber);  // starts a new round, drops old votes
		void  Close();
		void  Submit(std::string_view a_user, std::string_view a_message);
		Tally GetTally() const;

	private:
		mutable std::mutex                           _lock;
		bool                                         _open{ false };
		int                                          _firstNumber{ 1 };
		std::vector<int>                             _counts;
		std::unordered_map<std::string, std::size_t> _votes;  // user -> option (a new message changes the vote)
	};
}
