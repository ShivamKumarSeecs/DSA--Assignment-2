# DSA--Assignment-2
BSCS-15-D
# eBay-Style Proxy Bidding Marketplace (C++17)

A single-file C++17 console application simulating an eBay-style auction marketplace with automatic proxy bidding, bid retractions, Buy It Now instant purchases, user profiles, and logical clock expiration.

## Team Members
| Name | CMS ID |
| :--- | :--- |
| Shivam Kumar | 555585 |
| Sabeeh Ahmad | 554151 |
| Danyal Asfar | 552124 |
| Aayan Siddiqui | 570014 |

## Features
- **User Profiles:** Create and switch between accounts to track listed items, active bids, and won items.
- **Seller Listings:** List items with a custom starting price, minimum bid increment, auction duration, and optional Buy It Now price.
- **Automatic Proxy Bidding:** Buyers submit a secret maximum budget; the visible price automatically updates to `min(leaderMax, secondMax + minIncrement)` in $O(1)$ time, with ties broken by earlier timestamp.
- **Buy It Now:** Allows instant purchase before regular bidding begins; automatically disables once the first proxy bid is placed.
- **Bid Retraction:** Buyers can withdraw an active bid while an auction is open, promoting the next-highest bidder and recalculating the price in $O(\log n)$ time.
- **Logical Clock & Auto-Closing:** Advance simulated time to close expired auctions automatically.
- **Audit Log & Automated Tests:** Per-item chronological event log and 7 built-in verification tests executed at startup.

## Data Structures Used
- **Custom Binary Max-Heap (`BidMaxHeap`):** Stores active proxy bids per item ordered by `(maxBid DESC, timestamp ASC)` for $O(1)$ access to the leader (`heap[0]`) and runner-up (`max(heap[1], heap[2])`).
- **Custom Separate-Chaining Hash Table (`SimpleHashTable`):** Built with `std::vector<std::list<HashEntry>>` using polynomial rolling hashing to map usernames to profiles and bidder names to heap indices in $O(1)$ average time.
- **Min-Priority Queue (`std::priority_queue`):** Tracks open auctions by `endTime` to close expired listings in $O(\log A)$ time using lazy deletion for Buy It Now items.
- **Doubly Linked List (`std::list<std::string>`):** Maintains an append-only chronological audit log for each auction.

## How to Compile and Run

### GCC / MinGW
```bash
g++ -std=c++17 -Wall -Wextra main.cpp -o marketplace
./marketplace

