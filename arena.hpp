// UHFT hugepage backed arena// 06.04.26// ZeroK 
// changed void* to std::byte* for raw memory// 15.04.26// ZeroK

#pragma once

#include <cstdint>
#include <cstddef>
#include <sys/mman.h>   // for mmap, munmap, mlock, munlock
#include <print>       
// #include <new>
#include <memory>	// for construct_at
#include <type_traits>
#include <bit>		// for std::has_single_bit
#include <concepts>	// for std::constructible_to/from

// #define ARENA_COMPILER_BARRIER() asm volatile ("" : : : "memory")

// if arena size is 4GB or less, use 4 byte unsigned int for offset
// else use 8 byte unsigned int
inline constexpr std::size_t FOUR_GB { 4ull * 1024 * 1024 * 1024 };

template <std::size_t CapacityBytes>
using ArenaOffset = std::conditional_t < ( CapacityBytes <= FOUR_GB ), 
      					  std::uint32_t, std::size_t 
				       >;

template <std::size_t Max_Cap = FOUR_GB>
class Arena {
	using Offset_T = ArenaOffset<Max_Cap>;

private:

    // hot data - accessed on every allocate
    static constexpr std::size_t CACHELINE { 64uz };

    alignas( CACHELINE ) 
    Offset_T offset_ {};
    
    [[ maybe_unused ]] 
    std::byte pad_ [ CACHELINE - sizeof(offset_) ];
    
    // cold data - on separate cache line - avoid false sharing
    std::size_t size_ {};
    std::byte* memory_ { nullptr };

    // pre-touch pages
    // fault all pages into RAM 
    // call warm_cache() before hot path
    void touch_all_pages() noexcept {

        constexpr std::size_t page_size = 2uz * 1024 * 1024;   // pre-touch 2MB pages

        auto* volatile mem = reinterpret_cast<volatile std::uint8_t*>( memory_ );

        for (auto i {0uz}; i < size_; i += page_size) mem[i] = 0; 
    }


public:

    explicit Arena ( std::size_t size ) noexcept : size_( size ) {

	if ( size_ == 0 ) {
	    std::println( stderr, "[Arena] FATAL : size must be greater than zero" );
	    std::terminate();
	}
	if ( size_ > std::numeric_limits<Offset_T>::max() ) {
	    std::println( stderr, "[Arena] FATAL : size must be within Offset_T limit" );
	    std::terminate();
	}

        // Hugepage backed and lock memory
        void* raw = ::mmap ( nullptr, size_,
                             PROT_READ | PROT_WRITE, 
                             MAP_PRIVATE | MAP_ANONYMOUS | MAP_HUGETLB,
                             -1, 0 );

        // terminate on failure
        if ( raw == MAP_FAILED ) {
		std::println( stderr, "[Arena] FATAL : hugepage allocation failed.\n"
                              "Check hugepage pool (/proc/sys/vm/nr_hugepages) and alignment");
                
		std::terminate();
        }

	memory_ = static_cast<std::byte*>( raw );

        // lock memory 
        if ( ::mlock( memory_, size ) != 0 ) { 

		std::println( stderr, "[Arena] FATAL : mlock failed.\n"
                              "Check R_LIMIT_MEMLOCK or run as root." );

            	::munmap( memory_, size_ );
            	memory_ = nullptr;
            	std::terminate();
        }

        // pre-touch pages
        touch_all_pages(); 
    }

    ~Arena() {
        if ( memory_ != nullptr ) {
            ::munlock( memory_, size_ );
            ::munmap( memory_, size_ );
            memory_ = nullptr;
        }
    }

    // no exceptions allocation, with default cache line 64 bytes
    [[nodiscard]] 
    std::byte* allocate(std::size_t size, std::size_t alignment = CACHELINE) noexcept {

	if ( alignment == 0 || !std::has_single_bit( alignment ) || memory_ == nullptr ) {
		return nullptr;
	}        
	
	const auto current  =  std::bit_cast<std::uintptr_t>( memory_ + offset_ );
	const auto mask     =  static_cast<std::uintptr_t>( alignment - 1 );
	const auto aligned  =  ( current + mask ) & ~mask;
        const std::size_t padding = static_cast<std::size_t>( aligned - current );

	const std::size_t available = size_ - offset_;
        if ( padding > available || 
	     size > available - padding ) return nullptr;

        offset_ += padding;
        std::byte* ptr = memory_ + offset_;
        offset_ += size;

        return ptr;
    }

    // create order
    template<typename T, typename... Args>
	    requires std::constructible_from<T, Args...>
    [[ nodiscard ]]
    T* create_order(Args&&... args) noexcept (std::is_nothrow_constructible_v<T, Args...>) {

        std::byte* ptr = allocate( sizeof(T), alignof(T) );
        if (!ptr) return nullptr;

        // return ::new ( ptr ) T ( std::forward<Args>( args )... );
	return  std::construct_at( reinterpret_cast<T*>( ptr ), 
				   std::forward<Args>( args )... );
    }

    // warm cache before hot path
    // L1 residency
    void warm_cache() noexcept {

        constexpr std::size_t PREFETCH_DIST { CACHELINE * 8 }; // Prefetch Distance
        volatile std::uint8_t sink {};    // prevent compiler from optimizing
	std::size_t acc {};

        // prefetch + read
        for ( auto i {0uz}; i < size_; i += CACHELINE ) {
		if ( i + PREFETCH_DIST < size_ ) { 	// prefetch next 8 lines
            		__builtin_prefetch( memory_ + i + PREFETCH_DIST, 1, 3);    
		}
		acc += memory_[i];
        }

        sink ^= static_cast<std::uint8_t>( acc ); // read current line
        (void) sink;    // prevent optimization
    }


    // reset without calling destructor (PREFERRED IN HOT PATH)
    void reset() noexcept { offset_ = 0; }


    // statistics
    [[ nodiscard ]] std::size_t used()      const noexcept { return offset_; }
    [[ nodiscard ]] std::size_t available() const noexcept { return size_ - offset_; }
    [[ nodiscard ]] std::size_t capacity()  const noexcept { return size_; }


    // prevent copying/moving
    Arena (const Arena&)                = delete;
    Arena& operator=(const Arena&)      = delete;
    Arena (Arena&&) noexcept            = delete;
    Arena& operator=(Arena&&) noexcept  = delete;
};

// first run this in CLI to preallocate '20' hugepages: sudo sh -c 'echo 20 > /proc/sys/vm/nr_hugepages'
// or echo 20 | sudo tee /proc/sys/vm/nr_hugepages
// for reset use : echo 0 | sudo tee /proc/sys/vm/nr_hugepages
// for info : grep Huge /proc/meminfo
// check which hugepage size is available in linux : ls /sys/kernel/mm/hugepages/  
// set the hugepage size to 2MB : echo 20 | sudo tee /sys/kernel/mm/hugepages/hugepages-2048kB/nr_hugepages

