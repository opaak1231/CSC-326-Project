#pragma once
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace ds {

struct Step {
    string msg;
    map<int, string> marks;
    int shown = -1;
    bool frame = true;
};
using Trace = function<void(const Step&)>;

class Traceable {
public:
    Trace trace;
    void emit(const string& msg, map<int, string> marks = {}, int shown = -1,
              bool frame = true) const {
        if (trace) trace(Step{msg, move(marks), shown, frame});
    }
};

//  Dynamic Array
class DynArray : public Traceable {
    int* buf_;
    int size_ = 0;
    int cap_;

    void grow() {
        int nc = cap_ * 2;
        int* nb = new int[nc]();
        for (int i = 0; i < size_; ++i) nb[i] = buf_[i];
        delete[] buf_;
        buf_ = nb;
        cap_ = nc;
    }

public:
    int lastComparisons = 0;

    explicit DynArray(int cap = 4) : buf_(new int[cap]()), cap_(cap) {}
    ~DynArray() { delete[] buf_; }
    DynArray(const DynArray&) = delete;
    DynArray& operator=(const DynArray&) = delete;

    int size() const { return size_; }
    int capacity() const { return cap_; }
    int at(int i) const { return buf_[i]; }

    void append(int v) {
        if (size_ == cap_) grow();
        buf_[size_++] = v;
    }

    int search(int v) {
        lastComparisons = 0;
        for (int i = 0; i < size_; ++i) {
            ++lastComparisons;
            bool hit = buf_[i] == v;
            emit("Compare arr[" + to_string(i) + "] = " + to_string(buf_[i]) + " with " +
                     to_string(v) + (hit ? "  -> MATCH!" : "  -> no"),
                 {{i, hit ? "^FOUND" : "^check"}}, size_);
            if (hit) return i;
        }
        return -1;
    }

    int insertAt(int idx, int v) {
        if (idx < 0 || idx > size_) return -1;
        if (size_ == cap_) {
            int old = cap_;
            grow();
            emit("CAPACITY FULL! Allocated a bigger array: " + to_string(old) + " -> " +
                     to_string(cap_) + " and copied " + to_string(size_) + " elements.",
                 {}, size_);
        }
        int shifts = 0;
        for (int j = size_; j > idx; --j) {
            buf_[j] = buf_[j - 1];
            ++shifts;
            emit("shift arr[" + to_string(j - 1) + "] -> arr[" + to_string(j) + "]   (value " +
                     to_string(buf_[j]) + ")",
                 {{j, "<-copy"}, {j - 1, "(old)"}}, size_ + 1);
        }
        buf_[idx] = v;
        ++size_;
        emit("Place " + to_string(v) + " at index " + to_string(idx) + ".", {{idx, "^NEW"}}, size_);
        return shifts;
    }

    int removeAt(int idx, int& removed) {
        if (idx < 0 || idx >= size_) return -1;
        removed = buf_[idx];
        emit("Removing arr[" + to_string(idx) + "] = " + to_string(removed) + ".", {{idx, "^REMOVE"}}, size_);
        int shifts = 0;
        for (int j = idx; j < size_ - 1; ++j) {
            buf_[j] = buf_[j + 1];
            ++shifts;
            emit("shift arr[" + to_string(j + 1) + "] -> arr[" + to_string(j) + "]   (value " +
                     to_string(buf_[j]) + ")",
                 {{j, "<-copy"}, {j + 1, "(old)"}}, size_);
        }
        --size_;
        buf_[size_] = 0;
        emit("Size shrinks to " + to_string(size_) + ".", {}, size_);
        return shifts;
    }
};

//  Singly Linked List
struct Node {
    int val;
    Node* next;
    explicit Node(int v, Node* n = nullptr) : val(v), next(n) {}
};

class SList : public Traceable {
    Node* head_ = nullptr;
    int n_ = 0;

public:
    SList() = default;
    ~SList() {
        while (head_) { Node* t = head_; head_ = head_->next; delete t; }
    }
    SList(const SList&) = delete;
    SList& operator=(const SList&) = delete;

    const Node* head() const { return head_; }
    int size() const { return n_; }

    void append(int v) {
        Node* nn = new Node(v);
        if (!head_) head_ = nn;
        else { Node* t = head_; while (t->next) t = t->next; t->next = nn; }
        ++n_;
    }

    int search(int v) {
        int i = 0;
        for (Node* cur = head_; cur; cur = cur->next, ++i) {
            bool hit = cur->val == v;
            emit("cur -> node #" + to_string(i) + " (value " + to_string(cur->val) + ")" +
                     (hit ? "  -> MATCH!" : "  -> no, follow next"),
                 {{i, hit ? "^FOUND" : "^cur"}});
            if (hit) return i;
        }
        emit("cur became nullptr: reached the end of the chain.", {}, -1, false);
        return -1;
    }

    void insertFront(int v) {
        Node* nn = new Node(v, head_);
        emit("new->next = head;", {}, -1, false);
        head_ = nn;
        ++n_;
        emit("head = new;", {{0, "^NEW"}});
    }

    void insertEnd(int v) {
        Node* nn = new Node(v);
        if (!head_) {
            head_ = nn;
            ++n_;
            emit("List was empty: head = new.", {{0, "^NEW"}});
            return;
        }
        int i = 0;
        Node* cur = head_;
        while (cur->next) {
            emit("walking: cur at node #" + to_string(i) + ", next is not nullptr -> advance", {{i, "^cur"}});
            cur = cur->next;
            ++i;
        }
        emit("cur at tail (node #" + to_string(i) + "): its next is nullptr.", {{i, "^tail"}});
        cur->next = nn;
        ++n_;
        emit("tail->next = new;", {{i + 1, "^NEW"}});
    }

    bool insertAfter(int pos, int v) {
        if (pos < 0 || pos >= n_) return false;
        Node* cur = head_;
        for (int i = 0; i < pos; ++i) {
            emit("walking: cur at node #" + to_string(i) + " -> advance", {{i, "^cur"}});
            cur = cur->next;
        }
        emit("cur stops at node #" + to_string(pos) + ".", {{pos, "^cur"}});
        Node* nn = new Node(v, cur->next);
        emit("new->next = cur->next;   (new node adopts cur's old successor)", {}, -1, false);
        cur->next = nn;
        ++n_;
        emit("cur->next = new;         (cur now points at the new node)", {{pos + 1, "^NEW"}});
        return true;
    }

    bool deleteFront(int& removed) {
        if (!head_) return false;
        Node* old = head_;
        removed = old->val;
        emit("Node to delete: #0 (value " + to_string(removed) + ")", {{0, "^DELETE"}});
        head_ = old->next;
        delete old;
        --n_;
        emit("head = head->next;  delete old head;");
        return true;
    }

    bool deleteValue(int v) {
        if (!head_) return false;
        Node* prev = nullptr;
        Node* cur = head_;
        int i = 0;
        while (cur && cur->val != v) {
            map<int, string> m{{i, "^cur"}};
            if (i > 0) m[i - 1] = "^prev";
            emit("node #" + to_string(i) + " has value " + to_string(cur->val) +
                     " - not it, advance (prev = cur)",
                 m);
            prev = cur;
            cur = cur->next;
            ++i;
        }
        if (!cur) {
            emit("cur reached nullptr.", {}, -1, false);
            return false;
        }
        map<int, string> m{{i, "^TARGET"}};
        if (i > 0) m[i - 1] = "^prev";
        emit("Target found at node #" + to_string(i) + ".", m);
        string how;
        if (!prev) { head_ = cur->next; how = "Target is the head: head = head->next;"; }
        else { prev->next = cur->next; how = "Bypass the target: prev->next = cur->next;"; }
        delete cur;
        --n_;
        emit(how + "  delete target;");
        return true;
    }

    int clear() {
        int freed = 0;
        while (head_) {
            Node* t = head_;
            int v = t->val;
            head_ = t->next;
            delete t;
            --n_;
            ++freed;
            emit("freed node with value " + to_string(v));
        }
        return freed;
    }
};

//  Stack (LIFO)
template <class T>
class Stack : public Traceable {
    vector<T> items_;
    int cap_;

public:
    explicit Stack(int capacity = 0) : cap_(capacity) {}

    bool push(const T& v) {
        if (full()) return false;
        items_.push_back(v);
        return true;
    }
    bool pop(T& out) {
        if (items_.empty()) return false;
        out = items_.back();
        items_.pop_back();
        return true;
    }
    bool top(T& out) const {
        if (items_.empty()) return false;
        out = items_.back();
        return true;
    }
    bool empty() const { return items_.empty(); }
    int size() const { return (int)items_.size(); }
    int capacity() const { return cap_; }
    bool full() const { return cap_ > 0 && (int)items_.size() >= cap_; }
    const vector<T>& items() const { return items_; }
};

inline string reverseString(const string& s, Stack<char>& st) {
    st.emit("Phase 1: PUSH every character, left to right.", {}, -1, false);
    for (char c : s) {
        st.push(c);
        st.emit(string("push '") + c + "'");
    }
    st.emit("Phase 2: POP every character - last in, first out!", {}, -1, false);
    string out;
    char c;
    while (st.pop(c)) {
        out += c;
        st.emit(string("pop '") + c + "'   reversed so far: \"" + out + "\"");
    }
    return out;
}

inline bool isOpener(char c) { return c == '(' || c == '[' || c == '{'; }
inline bool isCloser(char c) { return c == ')' || c == ']' || c == '}'; }
inline bool matches(char o, char c) {
    return (o == '(' && c == ')') || (o == '[' && c == ']') || (o == '{' && c == '}');
}

struct BalanceResult {
    bool balanced;
    string reason;
};

inline BalanceResult checkBalanced(const string& e, Stack<char>& st) {
    for (size_t i = 0; i < e.size(); ++i) {
        char c = e[i];
        if (isOpener(c)) {
            st.push(c);
            st.emit(string("char '") + c + "' at position " + to_string(i) + " is an OPENER -> push");
        } else if (isCloser(c)) {
            st.emit(string("char '") + c + "' at position " + to_string(i) +
                        " is a CLOSER -> must match top",
                    {}, -1, false);
            char t;
            if (!st.top(t))
                return {false, string("UNDERFLOW: '") + c + "' has no opener to match - UNBALANCED"};
            if (!matches(t, c))
                return {false, string("MISMATCH: top is '") + t + "' but found '" + c + "' - UNBALANCED"};
            st.pop(t);
            st.emit(string("top '") + t + "' matches '" + c + "' -> pop");
        }
    }
    if (!st.empty())
        return {false, "Expression ended but " + to_string(st.size()) + " opener(s) remain - UNBALANCED"};
    return {true, "The stack is empty at the end - BALANCED!"};
}

//  Circular Queue (FIFO)
class CircularQueue {
public:
    static constexpr int CAP = 6;

    struct EnqueueResult { bool ok; int slot; bool wrapped; };
    struct DequeueResult { bool ok; int value; int index; bool wrapped; };

private:
    int a_[CAP] = {0};
    int front_ = 0;
    int cnt_ = 0;

public:
    int capacity() const { return CAP; }
    int size() const { return cnt_; }
    bool empty() const { return cnt_ == 0; }
    bool full() const { return cnt_ == CAP; }
    int frontIndex() const { return front_; }
    int rearIndex() const { return cnt_ ? (front_ + cnt_ - 1) % CAP : -1; }
    int nextSlot() const { return (front_ + cnt_) % CAP; }
    bool occupied(int i) const { return ((i - front_ + CAP) % CAP) < cnt_; }
    int at(int i) const { return a_[i]; }

    EnqueueResult enqueue(int v) {
        if (full()) return {false, -1, false};
        int slot = nextSlot();
        a_[slot] = v;
        ++cnt_;
        return {true, slot, cnt_ > 1 && slot == 0};
    }
    DequeueResult dequeue() {
        if (empty()) return {false, 0, -1, false};
        int old = front_;
        int v = a_[old];
        front_ = (front_ + 1) % CAP;
        --cnt_;
        return {true, v, old, old == CAP - 1};
    }
    bool front(int& out) const {
        if (empty()) return false;
        out = a_[front_];
        return true;
    }
    bool back(int& out) const {
        if (empty()) return false;
        out = a_[rearIndex()];
        return true;
    }
};

}
