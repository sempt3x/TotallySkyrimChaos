#include "Twitch/VoteBox.h"

namespace Chaos
{
	VoteBox& VoteBox::Get()
	{
		static VoteBox singleton;
		return singleton;
	}

	void VoteBox::Open(std::size_t a_optionCount, int a_firstNumber)
	{
		std::lock_guard lock(_lock);
		_open = a_optionCount > 0;
		_firstNumber = a_firstNumber;
		_counts.assign(a_optionCount, 0);
		_votes.clear();
	}

	void VoteBox::Close()
	{
		std::lock_guard lock(_lock);
		_open = false;
		_counts.clear();
		_votes.clear();
	}

	void VoteBox::Submit(std::string_view a_user, std::string_view a_message)
	{
		// only messages that consist of the number alone count ("2", " 2 "), like in other chaos mods
		const auto first = a_message.find_first_not_of(" \t");
		if (first == std::string_view::npos) {
			return;
		}
		const auto last = a_message.find_last_not_of(" \t\r\n");
		const auto text = a_message.substr(first, last - first + 1);
		if (text.empty() || text.size() > 2 || !std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; })) {
			return;
		}
		const int number = std::stoi(std::string(text));

		std::lock_guard lock(_lock);
		if (!_open) {
			return;
		}
		const int index = number - _firstNumber;
		if (index < 0 || index >= static_cast<int>(_counts.size())) {
			return;
		}

		std::string user(a_user);
		if (const auto it = _votes.find(user); it != _votes.end()) {
			if (it->second == static_cast<std::size_t>(index)) {
				return;
			}
			--_counts[it->second];
			it->second = static_cast<std::size_t>(index);
		} else {
			_votes.emplace(std::move(user), static_cast<std::size_t>(index));
		}
		++_counts[static_cast<std::size_t>(index)];
	}

	VoteBox::Tally VoteBox::GetTally() const
	{
		std::lock_guard lock(_lock);
		Tally tally;
		tally.open = _open;
		tally.firstNumber = _firstNumber;
		tally.counts = _counts;
		tally.total = static_cast<int>(_votes.size());
		return tally;
	}
}
