// swapback vector // 06.12.26 // ZeroK

// WHAT: a substitute to std::vector erase that happens in TC O(n)
// we erase elements in TC O(1) with swap_erase()
// the order of elements doesnt matter

/* HOW: Erase operation : swap_erase()
* select pos at which the element needs to be erased
* overwrite it with element at n-1 pos
* reduce the n to n-1 by popping the last element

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
	static_assert( !std::is_same_v<T, bool>, "vector<bool> is not permissible\n" );
	std::vector<T> data_;


public:
	SwapBackVector() = default; 

	explicit SwapBackVector ( std::size_t initial_cap ) {
		return data_.reserve( initial_cap );
	}

	
	void reserve ( std::size_t new_cap ) { data_.reserve( new_cap ); }

	void clear() noexcept { data_.clear(); }


	void push_back ( const T& val ) { data_.push_back( val ); }

	void push_back ( T&& val ) { data_.push_back( std::move( val ) ); }


	template <typename... Args>
	decltype (auto) emplace_back ( Args&&... args ) {
		return data_.emplace_back( std::forward<Args>( args )... );
	}


	// O(1) erase
	// return true if last element was swapped with erased element
	void swap_erase ( std::size_t idx ) noexcept ( std::is_nothrow_move_assignable_v<T>
						    && std::is_nothrow_destructible_v<T> )
	{
		static_assert( std::is_move_assignable_v<T> );
		assert( idx < data_.size() );

		const auto last_idx { data_.size() - 1 };
		const bool moved = ( idx != last_idx );

		if ( moved ) data_[idx] = std::move( data_[last_idx] );

		data_.pop_back();
	}


	// stats
	[[ nodiscard ]] bool empty() 		const noexcept { return data_.empty(); }
	[[ nodiscard ]] std::size_t size() 	const noexcept { return data_.size(); }
	[[ nodiscard ]] std::size_t capacity() 	const noexcept { return data_.capacity(); }


	// read
	[[ nodiscard ]] 
	T& operator[]( std::size_t idx ) noexcept {
		assert( idx < data_.size() );
		return data_[idx];
	}

	[[ nodiscard ]] 
	const T& operator[]( std::size_t idx ) const noexcept {
		assert( idx < data_.size() );
		return data_[idx];
	}


	// iterators
	[[ nodiscard ]] T* data() 		noexcept { return data_.data(); }
	[[ nodiscard ]] const T* data() const 	noexcept { return data_.data(); }

	[[ nodiscard ]] T* begin() 		noexcept { return data_.data(); }
	[[ nodiscard ]] const T* begin() const  noexcept { return data_.data(); }

	[[ nodiscard ]] T* end() 	     noexcept { return data_.data() + data_.size(); }
	[[ nodiscard ]] const T* end() const noexcept { return data_.data() + data_.size(); }

};

} // namespace



