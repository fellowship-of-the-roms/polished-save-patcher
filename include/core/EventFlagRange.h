#pragma once

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>

/// A consecutive run of old event IDs with consecutive destinations in the new ROM.
struct EventFlagRange {
	uint16_t firstSource, lastSource, firstDestination;
};

/// These releases translate events one-to-one. A duplicated destination would
/// silently merge unrelated story flags when both sources are set.
template <std::size_t N>
constexpr bool validEventRanges(const EventFlagRange (&ranges)[N], unsigned eventCount) {
	for (std::size_t i = 0; i < N; ++i) {
		const auto& range = ranges[i];
		if (range.firstSource > range.lastSource || range.lastSource >= eventCount) return false;
		if (i && ranges[i - 1].lastSource >= range.firstSource) return false;
		const unsigned last = range.firstDestination + range.lastSource - range.firstSource;
		if (last >= eventCount) return false;
		for (std::size_t j = 0; j < i; ++j) {
			const auto& prior = ranges[j];
			const unsigned priorLast = prior.firstDestination + prior.lastSource - prior.firstSource;
			if (range.firstDestination <= priorLast && prior.firstDestination <= last) return false;
		}
	}
	return true;
}

/// Translate one event through disjoint ranges sorted by source ID.
/// Gaps, including retired events, return the historical 0xffff sentinel.
template <std::size_t N>
uint16_t mapEventFlag(const EventFlagRange (&ranges)[N], uint16_t source) {
	const auto range = std::lower_bound(std::begin(ranges), std::end(ranges), source,
		[](const EventFlagRange& entry, uint16_t id) { return entry.lastSource < id; });
	if (range == std::end(ranges) || source < range->firstSource) {
		return std::numeric_limits<uint16_t>::max();
	}
	return range->firstDestination + (source - range->firstSource);
}
