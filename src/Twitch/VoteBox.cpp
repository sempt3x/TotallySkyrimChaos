#include "Twitch/VoteBox.h"

#include <algorithm>
#include <numeric>

namespace Chaos
{
	VoteBox& VoteBox::Get()
	{
		static VoteBox singleton;
		return singleton;
	}

	std::vector<int> VoteBox::Open(std::size_t a_optionCount, int a_groupSize, VoteNumberMode a_mode, std::mt19937& a_rng)
	{
		std::lock_guard lock(_lock);
		std::vector<int> numbers;
		if (a_mode == VoteNumberMode::kRandom) {
			// Up to four choices leave at least five unused digits for the next round.
			for (int digit = 1; digit <= 9; ++digit) {
				if (std::ranges::find(_numbers, digit) == _numbers.end()) {
					numbers.push_back(digit);
				}
			}
			std::ranges::shuffle(numbers, a_rng);
			numbers.resize(a_optionCount);
		} else {
			// Use the configured group size even when fewer effects are available in a scene.
			const bool second = a_mode == VoteNumberMode::kAlternating && !_numbers.empty() && _numbers.front() == 1;
			numbers.resize(a_optionCount);
			std::iota(numbers.begin(), numbers.end(), second ? a_groupSize + 1 : 1);
		}
		_numbers = std::move(numbers);
		_open = !_numbers.empty();
		_counts.assign(_numbers.size(), 0);
		_votes.clear();
		return _numbers;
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
		const auto first = a_message.find_first_not_of(" \t\r\n");
		if (first == std::string_view::npos) {
			return;
		}
		const auto last = a_message.find_last_not_of(" \t\r\n");
		const auto text = a_message.substr(first, last - first + 1);
		if (text.size() != 1 || text.front() < '1' || text.front() > '9') {
			return;
		}
		const int number = text.front() - '0';

		std::lock_guard lock(_lock);
		if (!_open) {
			return;
		}
		const auto pos = std::ranges::find(_numbers, number);
		if (pos == _numbers.end()) {
			return;
		}
		const auto index = static_cast<std::size_t>(pos - _numbers.begin());

		std::string user(a_user);
		if (const auto it = _votes.find(user); it != _votes.end()) {
			if (it->second == index) {
				return;
			}
			--_counts[it->second];
			it->second = index;
		} else {
			_votes.emplace(std::move(user), index);
		}
		++_counts[index];
	}

	VoteBox::Tally VoteBox::GetTally() const
	{
		std::lock_guard lock(_lock);
		Tally tally;
		tally.open = _open;
		if (_open) {
			tally.numbers = _numbers;
		}
		tally.counts = _counts;
		tally.total = static_cast<int>(_votes.size());
		return tally;
	}
}
