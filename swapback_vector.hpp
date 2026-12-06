// swapback vector // 06.12.26 // ZeroK
// WHAT: a substitute to std::vector erase that happens in TC O(n)
// we erase elements in TC O(1) with swap_erase()
// the order of elements doesnt matter

/* HOW: Erase operation : swap_erase()
* select pos at which the element needs to be erased
* overwrite it with element at n-1 pos
* reduce the n to n-1

* we build a thin wrapper around already battle tested std::vector
** building custom data struc from scratch for later versions 
*/

#pragma once

#include <vector>
#include <cassert>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>


namespace zerok {

template <typename T>
class SwapBackVector {

private:
	std::vector<T> data_;


public:
	SwapBackVector() = default; 

	explicit SwapBackVector ( std::size_t initial_cap ) {
		return data_.reserve( initial_cap );
	}

};

} // namespace
