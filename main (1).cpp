// eBay-Style Proxy Bidding Marketplace (Data Structures & Algorithms assignment)
// Build: g++ -std=c++17 -Wall -Wextra main.cpp -o marketplace

#include <iostream>
#include <string>
#include <vector>
#include <list>
#include <queue>
#include <iomanip>

// caps that keep int math (price + increment, time + duration) from overflowing
const int MAX_PRICE = 1000000000;
const int MAX_TIME = 1000000000;

// small helper so we do not need <algorithm> just for min()
static int smallerOf(int a, int b) {
    return (a < b) ? a : b;
}

// turns 150 into "$150" for printing and log messages
static std::string money(int amount) {
    return "$" + std::to_string(amount);
}

// --- SECTION 1: SimpleHashTable (separate chaining) ---

struct HashEntry {
    std::string key;  // text key, such as a username
    int value;        // integer stored for that key (an index)
};

class SimpleHashTable {
private:
    std::vector<std::list<HashEntry>> buckets;  // one chain (list) per bucket

    // polynomial rolling hash: hash = hash * 31 + c, then wrap into the bucket range
    std::size_t bucketOf(const std::string& key) const {
        unsigned long long hash = 0;
        for (char c : key) {
            hash = hash * 31 + static_cast<unsigned char>(c);
        }
        return static_cast<std::size_t>(hash % buckets.size());
    }

public:
    explicit SimpleHashTable(std::size_t bucketCount = 31)
        : buckets(bucketCount == 0 ? 31 : bucketCount) {}

    // insert a new key, or overwrite the value if the key already exists
    void put(const std::string& key, int value) {
        std::list<HashEntry>& chain = buckets[bucketOf(key)];
        for (HashEntry& entry : chain) {
            if (entry.key == key) {
                entry.value = value;
                return;
            }
        }
        chain.push_back(HashEntry{key, value});
    }

    // returns the stored value, or -1 when the key is missing
    int get(const std::string& key) const {
        const std::list<HashEntry>& chain = buckets[bucketOf(key)];
        for (const HashEntry& entry : chain) {
            if (entry.key == key) {
                return entry.value;
            }
        }
        return -1;
    }

    // removes the key if present; returns true when something was removed
    bool remove(const std::string& key) {
        std::list<HashEntry>& chain = buckets[bucketOf(key)];
        for (std::list<HashEntry>::iterator it = chain.begin(); it != chain.end(); ++it) {
            if (it->key == key) {
                chain.erase(it);
                return true;
            }
        }
        return false;
    }
};

// --- SECTION 2: BidMaxHeap (max-heap of proxy bids) ---

struct Bid {
    std::string bidderName;  // who placed the bid
    int maxBid;              // the hidden ceiling this bidder is willing to pay
    int timestamp;           // order in which the bid was placed (smaller = earlier)
};

class BidMaxHeap {
private:
    std::vector<Bid> heap;       // heap[0] is always the leading bid
    SimpleHashTable indexMap;    // maps bidder name to their index in the heap

    // higher maxBid wins; on equal maxBid the earlier timestamp wins
    static bool beats(const Bid& a, const Bid& b) {
        if (a.maxBid != b.maxBid) {
            return a.maxBid > b.maxBid;
        }
        return a.timestamp < b.timestamp;
    }

    // swap two nodes and keep indexMap in sync for both bidders
    void swapNodes(int i, int j) {
        Bid temp = heap[i];
        heap[i] = heap[j];
        heap[j] = temp;
        indexMap.put(heap[i].bidderName, i);
        indexMap.put(heap[j].bidderName, j);
    }

    // move a node up while it beats its parent
    void heapifyUp(int index) {
        while (index > 0) {
            int parent = (index - 1) / 2;
            if (beats(heap[index], heap[parent])) {
                swapNodes(index, parent);
                index = parent;
            } else {
                break;
            }
        }
    }

    // move a node down while one of its children beats it
    void heapifyDown(int index) {
        int count = size();
        while (true) {
            int left = 2 * index + 1;
            int right = 2 * index + 2;
            int best = index;  // index of the strongest node among parent and children
            if (left < count && beats(heap[left], heap[best])) {
                best = left;
            }
            if (right < count && beats(heap[right], heap[best])) {
                best = right;
            }
            if (best == index) {
                break;
            }
            swapNodes(index, best);
            index = best;
        }
    }

public:
    int size() const { return static_cast<int>(heap.size()); }
    bool isEmpty() const { return heap.empty(); }

    // the leading bid (only call when the heap is not empty)
    const Bid& top() const { return heap[0]; }

    // true if this bidder currently has an active bid
    bool contains(const std::string& bidderName) const {
        return indexMap.get(bidderName) != -1;
    }

    // returns the bidder's ceiling, or -1 if they have no bid
    int getMaxBid(const std::string& bidderName) const {
        int index = indexMap.get(bidderName);
        return (index == -1) ? -1 : heap[index].maxBid;
    }

    // read-only view of every active bid (used to clean up when an auction closes)
    const std::vector<Bid>& allBids() const { return heap; }

    // add a brand-new bidder: append at the end, then bubble up
    void insertBid(const Bid& bid) {
        heap.push_back(bid);
        int index = size() - 1;
        indexMap.put(bid.bidderName, index);
        heapifyUp(index);
    }

    // change an existing bidder's ceiling and fix the heap in the right direction
    bool raiseBid(const std::string& bidderName, int newMax, int newTimestamp) {
        int index = indexMap.get(bidderName);
        if (index == -1) {
            return false;
        }
        heap[index].maxBid = newMax;
        heap[index].timestamp = newTimestamp;
        heapifyUp(index);
        heapifyDown(indexMap.get(bidderName));  // index may have changed after heapifyUp
        return true;
    }

    // O(log n) removal: swap with last element, pop, then repair the heap
    bool removeBidder(const std::string& bidderName) {
        int index = indexMap.get(bidderName);
        if (index == -1) {
            return false;
        }
        int last = size() - 1;
        if (index != last) {
            swapNodes(index, last);  // moves the target to the end of the array
        }
        heap.pop_back();
        indexMap.remove(bidderName);
        if (index < size()) {
            // the moved node may need to go up or down; if it moved up, the node now at
            // 'index' is the old parent, which already beats its children, so heapifyDown is a no-op
            heapifyUp(index);
            heapifyDown(index);
        }
        return true;
    }

    // price shown to everyone: just enough to beat the runner-up, never above the leader's ceiling
    int getVisiblePrice(int startPrice, int minIncrement) const {
        if (size() < 2) {
            return startPrice;  // 0 or 1 bids: nobody to compete against yet
        }
        // runner-up is always one of the root's two children
        const Bid* runnerUp = &heap[1];
        if (size() >= 3 && beats(heap[2], heap[1])) {
            runnerUp = &heap[2];
        }
        return smallerOf(heap[0].maxBid, runnerUp->maxBid + minIncrement);
    }

    // sanity check used by tests: heap order holds and indexMap matches the array
    bool isConsistent() const {
        for (int i = 0; i < size(); ++i) {
            if (indexMap.get(heap[i].bidderName) != i) {
                return false;
            }
            if (i > 0 && beats(heap[i], heap[(i - 1) / 2])) {
                return false;
            }
        }
        return true;
    }
};

// --- SECTION 3: Data records (User, Auction, ExpiryNode) ---

struct User {
    std::string username;
    std::vector<int> listedItemIds;     // items this user is selling
    std::vector<int> activeBidItemIds;  // open auctions where this user has a bid
    std::vector<int> wonItemIds;        // auctions this user has won
};

class Auction {
public:
    int id;
    std::string title;
    std::string seller;
    int startPrice;
    int minIncrement;
    int buyNowPrice;          // 0 means Buy It Now was never offered
    bool buyNowAvailable;     // true only until the first regular bid is accepted
    int endTime;              // logical clock time when the auction expires
    bool isOpen;
    std::string winner;       // "None" until closed with a winner
    int finalPrice;           // price paid by the winner
    std::string leaderName;   // cached current leader ("None" if no bids)
    int visiblePrice;         // cached current price shown to everyone
    BidMaxHeap bids;          // all active proxy bids
    std::list<std::string> historyLog;  // audit trail in chronological order

    Auction(int auctionId, const std::string& itemTitle, const std::string& sellerName,
            int start, int increment, int buyNow, int end)
        : id(auctionId), title(itemTitle), seller(sellerName), startPrice(start),
          minIncrement(increment), buyNowPrice(buyNow), buyNowAvailable(buyNow > 0),
          endTime(end), isOpen(true), winner("None"), finalPrice(0),
          leaderName("None"), visiblePrice(start) {}

    // recompute leader and visible price from the heap (call after every bid change)
    void refreshState() {
        if (bids.isEmpty()) {
            leaderName = "None";
            visiblePrice = startPrice;
        } else {
            leaderName = bids.top().bidderName;
            visiblePrice = bids.getVisiblePrice(startPrice, minIncrement);
        }
    }

    // lowest maxBid a brand-new bidder could place right now
    int nextMinBid() const {
        return bids.isEmpty() ? startPrice : visiblePrice + minIncrement;
    }

    // append a timestamped line to the audit log
    void addLog(int time, const std::string& message) {
        historyLog.push_back("[t=" + std::to_string(time) + "] " + message);
    }
};

// entry in the expiration queue
struct ExpiryNode {
    int auctionId;
    int endTime;
};

// comparator that puts the smallest endTime at priority_queue::top()
struct ExpiryCompare {
    bool operator()(const ExpiryNode& a, const ExpiryNode& b) const {
        if (a.endTime != b.endTime) {
            return a.endTime > b.endTime;
        }
        return a.auctionId > b.auctionId;
    }
};

using ExpiryMinHeap = std::priority_queue<ExpiryNode, std::vector<ExpiryNode>, ExpiryCompare>;

// --- SECTION 4: Marketplace (all business rules) ---

class Marketplace {
private:
    std::vector<User> users;          // every user profile
    SimpleHashTable userIndex;        // maps username to its index in the users vector
    std::vector<Auction> auctions;    // auction with id N lives at auctions[N - 1]
    ExpiryMinHeap expiryMinHeap;      // earliest-ending auction on top
    int currentTime = 0;              // logical clock in minutes
    int bidCounter = 0;               // increasing number used as bid timestamp
    int staleExpirySkipped = 0;       // how many already-closed expiry nodes were skipped
    bool silent = false;              // true = suppress console feedback (used by tests)

    // print feedback unless silent mode is on
    void say(const std::string& message) const {
        if (!silent) {
            std::cout << message << "\n";
        }
    }

    // remove one value from an int vector if it is there
    static void removeValue(std::vector<int>& list, int value) {
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (list[i] == value) {
                list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
                return;
            }
        }
    }

    static bool hasValue(const std::vector<int>& list, int value) {
        for (int item : list) {
            if (item == value) {
                return true;
            }
        }
        return false;
    }

    // smallest maxBid this bidder is allowed to place right now
    int minimumBidFor(const Auction& auction, const std::string& bidder) const {
        if (auction.bids.isEmpty()) {
            return auction.startPrice;                              // first bid on the item
        }
        if (auction.leaderName == bidder) {
            return auction.bids.getMaxBid(bidder) + auction.minIncrement;  // leader raising own ceiling
        }
        return auction.visiblePrice + auction.minIncrement;         // everyone else
    }

    // write leader-change and price-jump entries by comparing old and new state
    void logStateChange(Auction& auction, const std::string& oldLeader, int oldPrice, int time) {
        if (auction.leaderName != oldLeader) {
            if (auction.leaderName == "None") {
                auction.addLog(time, "No active bids remain; price reset to " + money(auction.startPrice));
            } else if (oldLeader == "None") {
                auction.addLog(time, auction.leaderName + " takes the lead at " + money(auction.visiblePrice));
            } else {
                auction.addLog(time, "Leader changed from " + oldLeader + " to " + auction.leaderName);
            }
        }
        if (auction.visiblePrice != oldPrice && auction.leaderName != "None") {
            auction.addLog(time, "Visible price moved from " + money(oldPrice) + " to " + money(auction.visiblePrice));
        }
    }

    // close an auction because its time ran out
    void closeExpiredAuction(Auction& auction) {
        auction.isOpen = false;
        if (auction.bids.isEmpty()) {
            auction.winner = "None";
            auction.finalPrice = 0;
            auction.addLog(auction.endTime, "Auction closed with no bids.");
            say("Auction #" + std::to_string(auction.id) + " (" + auction.title + ") closed with no bids.");
        } else {
            auction.winner = auction.leaderName;
            auction.finalPrice = auction.visiblePrice;
            int winnerPos = findUser(auction.winner);
            if (winnerPos != -1) {
                users[winnerPos].wonItemIds.push_back(auction.id);
            }
            auction.addLog(auction.endTime, "Auction closed. Winner: " + auction.winner + " at " + money(auction.finalPrice));
            say("Auction #" + std::to_string(auction.id) + " (" + auction.title + ") closed. Winner: "
                + auction.winner + " at " + money(auction.finalPrice));
        }
        // the auction is over, so nobody has an "active" bid on it any more
        for (const Bid& bid : auction.bids.allBids()) {
            int pos = findUser(bid.bidderName);
            if (pos != -1) {
                removeValue(users[pos].activeBidItemIds, auction.id);
            }
        }
    }

    // shorten text so table columns stay aligned
    static std::string fit(const std::string& text, std::size_t width) {
        if (text.size() < width) {
            return text;
        }
        return text.substr(0, width - 2) + "..";
    }

public:
    void setSilent(bool value) { silent = value; }
    int getCurrentTime() const { return currentTime; }
    int pendingExpiryCount() const { return static_cast<int>(expiryMinHeap.size()); }
    int getStaleExpirySkipped() const { return staleExpirySkipped; }

    // returns the user's index, or -1 if unknown
    int findUser(const std::string& name) const {
        return userIndex.get(name);
    }

    const User* getUser(const std::string& name) const {
        int pos = findUser(name);
        return (pos == -1) ? nullptr : &users[pos];
    }

    Auction* findAuction(int id) {
        if (id < 1 || id > static_cast<int>(auctions.size())) {
            return nullptr;
        }
        return &auctions[id - 1];
    }

    const Auction* findAuction(int id) const {
        if (id < 1 || id > static_cast<int>(auctions.size())) {
            return nullptr;
        }
        return &auctions[id - 1];
    }

    // create the profile if new; either way the caller treats it as the active user
    void switchOrCreateUser(const std::string& name) {
        if (findUser(name) != -1) {
            say("Switched to existing profile '" + name + "'.");
            return;
        }
        User user;
        user.username = name;
        users.push_back(user);
        userIndex.put(name, static_cast<int>(users.size()) - 1);
        say("Created new profile '" + name + "'.");
    }

    // list a new item; returns the new item id, or -1 if rejected
    int listItem(const std::string& seller, const std::string& title, int startPrice,
                 int minIncrement, int duration, int buyNowPrice) {
        int sellerPos = findUser(seller);
        if (sellerPos == -1) {
            say("Rejected: unknown seller.");
            return -1;
        }
        if (title.empty()) {
            say("Rejected: title cannot be empty.");
            return -1;
        }
        if (startPrice < 0) {
            say("Rejected: start price cannot be negative.");
            return -1;
        }
        if (minIncrement <= 0) {
            say("Rejected: minimum increment must be greater than 0.");
            return -1;
        }
        if (duration <= 0) {
            say("Rejected: duration must be greater than 0 minutes.");
            return -1;
        }
        if (buyNowPrice < 0 || (buyNowPrice > 0 && buyNowPrice <= startPrice)) {
            say("Rejected: Buy It Now must be 0 (disabled) or strictly greater than the start price.");
            return -1;
        }
        if (startPrice > MAX_PRICE || minIncrement > MAX_PRICE || buyNowPrice > MAX_PRICE
            || duration > MAX_TIME - currentTime) {
            say("Rejected: a price or duration is too large.");
            return -1;
        }

        int id = static_cast<int>(auctions.size()) + 1;
        int endTime = currentTime + duration;
        auctions.push_back(Auction(id, title, seller, startPrice, minIncrement, buyNowPrice, endTime));
        users[sellerPos].listedItemIds.push_back(id);
        expiryMinHeap.push(ExpiryNode{id, endTime});  // so advanceTime can find it later

        std::string buyNowText = (buyNowPrice > 0) ? money(buyNowPrice) : "none";
        auctions.back().addLog(currentTime, "Listed by " + seller + ": start " + money(startPrice)
            + ", increment " + money(minIncrement) + ", Buy It Now " + buyNowText
            + ", ends at t=" + std::to_string(endTime));
        say("Item #" + std::to_string(id) + " '" + title + "' listed. Ends at t=" + std::to_string(endTime) + ".");
        return id;
    }

    // place or raise a proxy bid; returns true if accepted
    bool placeProxyBid(const std::string& bidder, int itemId, int maxBid) {
        int userPos = findUser(bidder);
        if (userPos == -1) {
            say("Rejected: unknown user.");
            return false;
        }
        Auction* auction = findAuction(itemId);
        if (auction == nullptr) {
            say("Rejected: auction #" + std::to_string(itemId) + " does not exist.");
            return false;
        }
        if (!auction->isOpen) {
            say("Rejected: auction #" + std::to_string(itemId) + " is closed.");
            return false;
        }
        if (auction->seller == bidder) {
            say("Rejected: you cannot bid on your own item.");
            return false;
        }
        if (maxBid > MAX_PRICE) {
            say("Rejected: bid is too large.");
            return false;
        }
        int minimumBid = minimumBidFor(*auction, bidder);
        if (maxBid < minimumBid) {
            say("Rejected: your maximum bid must be at least " + money(minimumBid) + ".");
            return false;
        }

        // remember the old state so we can log what changed
        std::string oldLeader = auction->leaderName;
        int oldPrice = auction->visiblePrice;

        ++bidCounter;  // each accepted bid gets a unique, increasing timestamp
        if (auction->bids.contains(bidder)) {
            auction->bids.raiseBid(bidder, maxBid, bidCounter);
            auction->addLog(currentTime, bidder + " raised proxy ceiling to " + money(maxBid));
        } else {
            auction->bids.insertBid(Bid{bidder, maxBid, bidCounter});
            auction->addLog(currentTime, bidder + " placed a proxy bid with ceiling " + money(maxBid));
            if (!hasValue(users[userPos].activeBidItemIds, itemId)) {
                users[userPos].activeBidItemIds.push_back(itemId);
            }
        }

        // the first regular bid permanently switches Buy It Now off
        if (auction->buyNowAvailable) {
            auction->buyNowAvailable = false;
            auction->addLog(currentTime, "Buy It Now disabled because bidding has started");
        }

        auction->refreshState();
        logStateChange(*auction, oldLeader, oldPrice, currentTime);

        say("Bid accepted on item #" + std::to_string(itemId) + ". Current price: " + money(auction->visiblePrice)
            + ", leader: " + auction->leaderName + ".");
        if (auction->leaderName != bidder) {
            say("Note: a higher hidden ceiling is ahead of yours, so you are currently outbid.");
        }
        return true;
    }

    // buy an untouched listing immediately at its Buy It Now price
    bool buyItNow(const std::string& buyer, int itemId) {
        int buyerPos = findUser(buyer);
        if (buyerPos == -1) {
            say("Rejected: unknown user.");
            return false;
        }
        Auction* auction = findAuction(itemId);
        if (auction == nullptr) {
            say("Rejected: auction #" + std::to_string(itemId) + " does not exist.");
            return false;
        }
        if (!auction->isOpen) {
            say("Rejected: auction #" + std::to_string(itemId) + " is closed.");
            return false;
        }
        if (auction->seller == buyer) {
            say("Rejected: you cannot buy your own item.");
            return false;
        }
        if (auction->buyNowPrice <= 0) {
            say("Rejected: this item has no Buy It Now option.");
            return false;
        }
        if (!auction->buyNowAvailable) {
            say("Rejected: Buy It Now is no longer available because bidding has started.");
            return false;
        }

        auction->isOpen = false;
        auction->winner = buyer;
        auction->finalPrice = auction->buyNowPrice;
        users[buyerPos].wonItemIds.push_back(itemId);
        auction->addLog(currentTime, buyer + " used Buy It Now at " + money(auction->finalPrice) + ". Auction closed.");
        say("You bought item #" + std::to_string(itemId) + " for " + money(auction->finalPrice) + ".");
        // its ExpiryNode stays in the priority queue; advanceTime will skip it (lazy deletion)
        return true;
    }

    // withdraw this bidder's proxy bid from an open auction
    bool retractBid(const std::string& bidder, int itemId) {
        int userPos = findUser(bidder);
        if (userPos == -1) {
            say("Rejected: unknown user.");
            return false;
        }
        Auction* auction = findAuction(itemId);
        if (auction == nullptr) {
            say("Rejected: auction #" + std::to_string(itemId) + " does not exist.");
            return false;
        }
        if (!auction->isOpen) {
            say("Rejected: auction #" + std::to_string(itemId) + " is closed.");
            return false;
        }
        if (!auction->bids.contains(bidder)) {
            say("Rejected: you have no active bid on item #" + std::to_string(itemId) + ".");
            return false;
        }

        std::string oldLeader = auction->leaderName;
        int oldPrice = auction->visiblePrice;

        auction->bids.removeBidder(bidder);               // O(log n) heap removal
        removeValue(users[userPos].activeBidItemIds, itemId);
        auction->addLog(currentTime, bidder + " retracted their bid");

        auction->refreshState();  // new leader and price (startPrice if 0 or 1 bids remain)
        logStateChange(*auction, oldLeader, oldPrice, currentTime);

        say("Bid retracted. Leader is now: " + auction->leaderName + ", price: " + money(auction->visiblePrice) + ".");
        return true;
    }

    // move the clock forward and close every auction that has expired
    bool advanceTime(int minutes) {
        if (minutes <= 0) {
            say("Rejected: minutes must be greater than 0.");
            return false;
        }
        if (minutes > MAX_TIME - currentTime) {
            say("Rejected: clock limit reached.");
            return false;
        }
        currentTime += minutes;
        say("Clock advanced to t=" + std::to_string(currentTime) + ".");

        while (!expiryMinHeap.empty() && expiryMinHeap.top().endTime <= currentTime) {
            ExpiryNode node = expiryMinHeap.top();
            expiryMinHeap.pop();
            Auction* auction = findAuction(node.auctionId);
            if (auction == nullptr || !auction->isOpen) {
                ++staleExpirySkipped;  // lazy deletion: already closed (e.g. Buy It Now), nothing to do
                continue;
            }
            closeExpiredAuction(*auction);
        }
        return true;
    }

    // print a table of all open auctions
    void browseAuctions() const {
        bool anyOpen = false;
        for (const Auction& auction : auctions) {
            if (auction.isOpen) {
                anyOpen = true;
                break;
            }
        }
        if (!anyOpen) {
            std::cout << "\nNo active auctions right now.\n";
            return;
        }

        std::cout << "\n" << std::left
                  << std::setw(5) << "ID" << std::setw(20) << "Title" << std::setw(12) << "Seller"
                  << std::setw(12) << "Price" << std::setw(12) << "Next Min" << std::setw(12) << "Buy Now"
                  << std::setw(12) << "Leader" << "Time Left\n";
        std::cout << std::string(93, '-') << "\n";
        for (const Auction& auction : auctions) {
            if (!auction.isOpen) {
                continue;
            }
            std::string buyNowText = auction.buyNowAvailable ? money(auction.buyNowPrice) : "N/A";
            std::cout << std::left
                      << std::setw(5) << auction.id
                      << std::setw(20) << fit(auction.title, 20)
                      << std::setw(12) << fit(auction.seller, 12)
                      << std::setw(12) << money(auction.visiblePrice)
                      << std::setw(12) << money(auction.nextMinBid())
                      << std::setw(12) << buyNowText
                      << std::setw(12) << fit(auction.leaderName, 12)
                      << (auction.endTime - currentTime) << " min\n";
        }
    }

    // print the audit log of one item (open or closed)
    void showAuditLog(int itemId) const {
        const Auction* auction = findAuction(itemId);
        if (auction == nullptr) {
            std::cout << "Auction #" << itemId << " does not exist.\n";
            return;
        }
        std::cout << "\n--- Audit log for item #" << auction->id << " '" << auction->title << "' ("
                  << (auction->isOpen ? "open" : "closed") << ") ---\n";
        for (const std::string& line : auction->historyLog) {
            std::cout << "  " << line << "\n";
        }
    }

    // print one user's listings, active bids and won items
    void showProfile(const std::string& username) const {
        int pos = findUser(username);
        if (pos == -1) {
            std::cout << "Unknown user.\n";
            return;
        }
        const User& user = users[pos];
        std::cout << "\n--- Profile: " << user.username << " ---\n";

        std::cout << "Listings:\n";
        if (user.listedItemIds.empty()) {
            std::cout << "  (none)\n";
        }
        for (int id : user.listedItemIds) {
            const Auction* auction = findAuction(id);
            if (auction == nullptr) {
                continue;
            }
            std::cout << "  #" << id << " " << auction->title << " - ";
            if (auction->isOpen) {
                std::cout << "open, price " << money(auction->visiblePrice) << "\n";
            } else {
                std::cout << "closed, winner " << auction->winner;
                if (auction->winner != "None") {
                    std::cout << " at " << money(auction->finalPrice);
                }
                std::cout << "\n";
            }
        }

        std::cout << "Active bids:\n";
        if (user.activeBidItemIds.empty()) {
            std::cout << "  (none)\n";
        }
        for (int id : user.activeBidItemIds) {
            const Auction* auction = findAuction(id);
            if (auction == nullptr) {
                continue;
            }
            std::cout << "  #" << id << " " << auction->title << " - your ceiling "
                      << money(auction->bids.getMaxBid(username)) << ", price " << money(auction->visiblePrice)
                      << ", " << (auction->leaderName == username ? "LEADING" : "outbid") << "\n";
        }

        std::cout << "Won items:\n";
        if (user.wonItemIds.empty()) {
            std::cout << "  (none)\n";
        }
        for (int id : user.wonItemIds) {
            const Auction* auction = findAuction(id);
            if (auction == nullptr) {
                continue;
            }
            std::cout << "  #" << id << " " << auction->title << " - paid " << money(auction->finalPrice) << "\n";
        }
    }
};

// --- SECTION 5: Automated tests, input helpers, and CLI menu ---

// quick copy of an auction's visible state, used to prove rejected actions change nothing
struct AuctionSnapshot {
    std::string leader;
    int price;
    int bidCount;
    bool open;
    std::size_t logSize;
};

static AuctionSnapshot takeSnapshot(const Auction& auction) {
    return AuctionSnapshot{auction.leaderName, auction.visiblePrice, auction.bids.size(),
                           auction.isOpen, auction.historyLog.size()};
}

static bool sameSnapshot(const AuctionSnapshot& a, const AuctionSnapshot& b) {
    return a.leader == b.leader && a.price == b.price && a.bidCount == b.bidCount
        && a.open == b.open && a.logSize == b.logSize;
}

// create a quiet marketplace with a seller and three bidders
static void setupTestMarket(Marketplace& market) {
    market.setSilent(true);
    market.switchOrCreateUser("seller");
    market.switchOrCreateUser("alice");
    market.switchOrCreateUser("bob");
    market.switchOrCreateUser("carol");
}

// Test 1: first bid sets the leader but the price stays at startPrice
static bool testFirstBid() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Camera", 100, 10, 60, 0);
    bool accepted = market.placeProxyBid("alice", id, 150);
    Auction* auction = market.findAuction(id);
    return accepted && auction != nullptr && auction->leaderName == "alice"
        && auction->visiblePrice == 100 && auction->bids.size() == 1;
}

// Test 2: second bid makes the price jump to secondMax + minIncrement
static bool testProxyJump() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Camera", 100, 10, 60, 0);
    market.placeProxyBid("alice", id, 150);
    market.placeProxyBid("bob", id, 120);
    Auction* auction = market.findAuction(id);
    if (auction == nullptr || auction->leaderName != "alice" || auction->visiblePrice != 130) {
        return false;
    }
    market.placeProxyBid("carol", id, 200);  // carol overtakes; price = alice's 150 + 10
    return auction->leaderName == "carol" && auction->visiblePrice == 160;
}

// Test 3: equal ceilings go to the earlier bidder
static bool testTieBreaker() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Camera", 100, 10, 60, 0);
    market.placeProxyBid("alice", id, 200);
    market.placeProxyBid("bob", id, 200);
    Auction* auction = market.findAuction(id);
    return auction != nullptr && auction->leaderName == "alice" && auction->visiblePrice == 200
        && auction->bids.isConsistent();
}

// Test 4: retracting the leader promotes the runner-up and recalculates the price
static bool testRetractLeader() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Camera", 100, 10, 60, 0);
    market.placeProxyBid("alice", id, 300);
    market.placeProxyBid("bob", id, 200);
    market.placeProxyBid("carol", id, 250);
    Auction* auction = market.findAuction(id);
    if (auction == nullptr || auction->leaderName != "alice" || auction->visiblePrice != 260) {
        return false;
    }
    market.retractBid("alice", id);
    if (auction->leaderName != "carol" || auction->visiblePrice != 210 || auction->bids.size() != 2
        || auction->bids.contains("alice") || !auction->bids.isConsistent()) {
        return false;
    }
    market.retractBid("carol", id);  // only bob remains, so price falls back to startPrice
    return auction->leaderName == "bob" && auction->visiblePrice == 100 && auction->bids.isConsistent();
}

// Test 5: Buy It Now closes the item and the stale expiry node is skipped cleanly
static bool testBuyItNowAndStaleExpiry() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Laptop", 50, 5, 30, 200);
    bool bought = market.buyItNow("bob", id);
    Auction* auction = market.findAuction(id);
    if (!bought || auction == nullptr || auction->isOpen || auction->winner != "bob" || auction->finalPrice != 200) {
        return false;
    }
    std::size_t logSizeBefore = auction->historyLog.size();
    market.advanceTime(60);  // passes the old endTime; the stale node must be skipped
    const User* buyer = market.getUser("bob");
    return buyer != nullptr && buyer->wonItemIds.size() == 1 && auction->winner == "bob"
        && auction->finalPrice == 200 && auction->historyLog.size() == logSizeBefore
        && market.pendingExpiryCount() == 0 && market.getStaleExpirySkipped() == 1;
}

// Test 6: a regular bid disables Buy It Now and later bids may exceed buyNowPrice
static bool testBuyNowDisabledByBid() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Laptop", 50, 5, 30, 200);
    market.placeProxyBid("alice", id, 60);
    Auction* auction = market.findAuction(id);
    if (auction == nullptr || auction->buyNowAvailable) {
        return false;
    }
    if (market.buyItNow("bob", id)) {
        return false;  // must be rejected now
    }
    bool bigBid = market.placeProxyBid("bob", id, 250);  // above the old buyNowPrice
    return bigBid && auction->isOpen && auction->leaderName == "bob";
}

// Test 7: invalid actions are rejected and leave the auction untouched
static bool testInvalidActions() {
    Marketplace market;
    setupTestMarket(market);
    int id = market.listItem("seller", "Watch", 100, 10, 60, 0);
    market.placeProxyBid("alice", id, 150);
    Auction* auction = market.findAuction(id);
    if (auction == nullptr) {
        return false;
    }
    AuctionSnapshot before = takeSnapshot(*auction);
    bool belowIncrement = market.placeProxyBid("bob", id, 105);     // needs at least 110
    bool selfBid = market.placeProxyBid("seller", id, 500);         // sellers cannot bid
    bool weakRaise = market.placeProxyBid("alice", id, 155);        // leader needs 150 + 10
    bool noSuchItem = market.placeProxyBid("bob", 99, 500);         // unknown auction
    if (belowIncrement || selfBid || weakRaise || noSuchItem || !sameSnapshot(before, takeSnapshot(*auction))) {
        return false;
    }
    market.advanceTime(100);  // closes the auction
    AuctionSnapshot closed = takeSnapshot(*auction);
    bool bidOnClosed = market.placeProxyBid("bob", id, 500);
    return !bidOnClosed && sameSnapshot(closed, takeSnapshot(*auction));
}

static void reportTest(int number, const std::string& name, bool passed, int& passCount) {
    std::cout << (passed ? "[PASS] " : "[FAIL] ") << "Test " << number << ": " << name << "\n";
    if (passed) {
        ++passCount;
    }
}

// run all 7 startup checks before the menu opens
static void runAutomatedTests() {
    std::cout << "Running startup verification...\n";
    int passCount = 0;
    reportTest(1, "First bid sets leader, price stays at startPrice", testFirstBid(), passCount);
    reportTest(2, "Second bid triggers proxy jump to secondMax + minIncrement", testProxyJump(), passCount);
    reportTest(3, "Equal maxBid tie-breaker favours earlier timestamp", testTieBreaker(), passCount);
    reportTest(4, "Leader retraction promotes runner-up and recalculates price", testRetractLeader(), passCount);
    reportTest(5, "Buy It Now closes listing; stale expiry node is skipped", testBuyItNowAndStaleExpiry(), passCount);
    reportTest(6, "Regular bid disables Buy It Now; bids may exceed buyNowPrice", testBuyNowDisabledByBid(), passCount);
    reportTest(7, "Invalid actions are rejected without changing state", testInvalidActions(), passCount);
    std::cout << passCount << "/7 tests passed.\n";
    if (passCount != 7) {
        std::cout << "WARNING: some tests failed; results below may be unreliable.\n";
    }
}

// discard a bad line so cin never gets stuck in a failed state
static void clearBadInput() {
    std::cin.clear();
    std::cin.ignore(100000, '\n');
}

// read a whole number; keeps asking until valid. Returns false only if input ends (EOF)
static bool readInt(const std::string& prompt, int& value) {
    std::cout << prompt;
    while (true) {
        if (std::cin >> value) {
            std::cin.ignore(100000, '\n');  // drop anything left on the line
            return true;
        }
        if (std::cin.eof()) {
            return false;
        }
        clearBadInput();
        std::cout << "Invalid input. Please enter a whole number: ";
    }
}

// read a full line of text (titles and usernames may contain spaces)
static bool readText(const std::string& prompt, std::string& text) {
    std::cout << prompt;
    return static_cast<bool>(std::getline(std::cin >> std::ws, text));
}

static void printMenu(const std::string& currentUser, int currentTime) {
    std::cout << "\n==========================================\n";
    std::cout << " eBay-Style Proxy Bidding Marketplace\n";
    std::cout << " Active user: " << (currentUser.empty() ? "(none)" : currentUser)
              << "  |  Clock: t = " << currentTime << " min\n";
    std::cout << "==========================================\n";
    std::cout << "  1. Switch / Create User Profile\n";
    std::cout << "  2. List an Item for Sale (Seller)\n";
    std::cout << "  3. Browse Active Auctions\n";
    std::cout << "  4. Place Proxy Bid (Buyer)\n";
    std::cout << "  5. Buy It Now (Buyer)\n";
    std::cout << "  6. Retract Active Bid (Buyer)\n";
    std::cout << "  7. View Item Audit Log\n";
    std::cout << "  8. View My Profile\n";
    std::cout << "  9. Advance Clock (Simulate Time Passing)\n";
    std::cout << "  0. Exit\n";
}

int main() {
    runAutomatedTests();

    Marketplace market;
    std::string currentUser;  // empty until the person picks a profile

    while (true) {
        printMenu(currentUser, market.getCurrentTime());
        int choice = 0;
        if (!readInt("Choose an option: ", choice)) {
            break;  // input ended
        }
        if (choice == 0) {
            std::cout << "Goodbye!\n";
            break;
        }
        if (choice < 0 || choice > 9) {
            std::cout << "Invalid option. Please choose 0-9.\n";
            continue;
        }

        // everything except profile switching, browsing, audit log and clock needs an active user
        bool needsUser = (choice == 2 || choice == 4 || choice == 5 || choice == 6 || choice == 8);
        if (needsUser && currentUser.empty()) {
            std::cout << "Please switch or create a user profile first (option 1).\n";
            continue;
        }

        bool inputOk = true;  // becomes false if input hits EOF mid-prompt
        switch (choice) {
            case 1: {
                std::string name;
                inputOk = readText("Enter username: ", name);
                if (inputOk) {
                    market.switchOrCreateUser(name);
                    currentUser = name;
                }
                break;
            }
            case 2: {
                std::string title;
                int startPrice = 0;
                int minIncrement = 0;
                int duration = 0;
                int buyNowPrice = 0;
                inputOk = readText("Item title: ", title)
                    && readInt("Start price: ", startPrice)
                    && readInt("Minimum bid increment: ", minIncrement)
                    && readInt("Duration in minutes: ", duration)
                    && readInt("Buy It Now price (0 to disable): ", buyNowPrice);
                if (inputOk) {
                    market.listItem(currentUser, title, startPrice, minIncrement, duration, buyNowPrice);
                }
                break;
            }
            case 3:
                market.browseAuctions();
                break;
            case 4: {
                int itemId = 0;
                int maxBid = 0;
                inputOk = readInt("Item ID: ", itemId) && readInt("Your maximum bid: ", maxBid);
                if (inputOk) {
                    market.placeProxyBid(currentUser, itemId, maxBid);
                }
                break;
            }
            case 5: {
                int itemId = 0;
                inputOk = readInt("Item ID: ", itemId);
                if (inputOk) {
                    market.buyItNow(currentUser, itemId);
                }
                break;
            }
            case 6: {
                int itemId = 0;
                inputOk = readInt("Item ID: ", itemId);
                if (inputOk) {
                    market.retractBid(currentUser, itemId);
                }
                break;
            }
            case 7: {
                int itemId = 0;
                inputOk = readInt("Item ID: ", itemId);
                if (inputOk) {
                    market.showAuditLog(itemId);
                }
                break;
            }
            case 8:
                market.showProfile(currentUser);
                break;
            case 9: {
                int minutes = 0;
                inputOk = readInt("Minutes to advance: ", minutes);
                if (inputOk) {
                    market.advanceTime(minutes);
                }
                break;
            }
            default:
                break;
        }
        if (!inputOk) {
            break;  // input ended
        }
    }
    return 0;
}
