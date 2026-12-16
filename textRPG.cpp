#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <map>
#include <string>
#include <thread>
#include <vector>

#include "structures.h"

// ############################################################################
//  A) RPG THEME HELPERS
// ############################################################################
static bool g_anim = true;  // small pauses between animation frames
static int g_xp = 0;        // every successful operation earns XP

static void pauseFrame(int ms = 400) {
    cout << flush;
    if (g_anim) this_thread::sleep_for(chrono::milliseconds(ms));
}

static string center(const string& s, int w) {
    if ((int)s.size() >= w) return s.substr(0, w);
    int l = (w - (int)s.size()) / 2;
    int r = w - (int)s.size() - l;
    return string(l, ' ') + s + string(r, ' ');
}

static void hr(char c = '=', int n = 66) { cout << string(n, c) << "\n"; }

static void title(const string& t) {
    cout << "\n";
    hr('=');
    cout << "  " << t << "\n";
    hr('=');
}

static void narrate(const string& s) { cout << "  > " << s << "\n"; }

static void banner(const string& s) {
    cout << "\n  !!" << string(s.size() + 2, '=') << "!!\n";
    cout << "  !! " << s << " !!\n";
    cout << "  !!" << string(s.size() + 2, '=') << "!!\n\n";
}

static void gain(int xp = 10) {
    g_xp += xp;
    cout << "  [+" << xp << " XP | total " << g_xp << " | level " << (g_xp / 50 + 1) << "]\n";
}

// ---- input helpers (flavour text lives here too) ----
static string trim(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static string prompt(const string& p) {
    cout << p << flush;
    string s;
    if (!getline(cin, s)) {
        cout << "\n\nThe adventurer fades into the mist... (end of input)\n";
        exit(0);  // input ended; stop instead of looping forever
    }
    return s;
}

static int askInt(const string& p, int lo, int hi) {
    while (true) {
        string s = trim(prompt(p));
        try {
            size_t pos = 0;
            int v = stoi(s, &pos);
            if (pos == s.size()) {
                if (v >= lo && v <= hi) return v;
                cout << "  The guardian shakes its head: enter a number from " << lo << " to " << hi << ".\n";
                continue;
            }
        } catch (...) {
        }
        cout << "  That is not a number the runes recognise. Try again.\n";
    }
}

static int askValue(const string& p) { return askInt(p, -999, 9999); }

// ############################################################################
//  B) ASCII RENDERERS (read-only views of the structures)
// ############################################################################

// ---- array: `shown` = how many cells hold valid values this frame ----
static void drawArray(const ds::DynArray& a, int shown, const map<int, string>& marks) {
    const int W = 7, PER = 8;
    cout << "\n";
    for (int s = 0; s < a.capacity(); s += PER) {
        int e = min(a.capacity(), s + PER);
        cout << "  index  ";
        for (int i = s; i < e; ++i) cout << center(to_string(i), W);
        cout << "\n  value  ";
        for (int i = s; i < e; ++i) {
            if (i < shown) cout << "[" << center(to_string(a.at(i)), W - 2) << "]";
            else cout << "[" << center(".", W - 2) << "]";
        }
        cout << "\n         ";
        for (int i = s; i < e; ++i) {
            auto it = marks.find(i);
            cout << center(it == marks.end() ? "" : it->second, W);
        }
        cout << "\n";
    }
    cout << "  size = " << a.size() << "   capacity = " << a.capacity() << "   free slots = "
         << (a.capacity() - a.size()) << "     ( [ . ] = unused cell )\n";
}

// ---- linked list ----
static void drawList(const ds::SList& l, const map<int, string>& marks) {
    cout << "\n";
    if (!l.head()) {
        cout << "  HEAD -> nullptr        (the list is empty)\n";
        return;
    }
    const int PER = 5;
    int n = l.size();
    vector<const ds::Node*> v;
    for (const ds::Node* p = l.head(); p; p = p->next) v.push_back(p);
    for (int s = 0; s < n; s += PER) {
        int e = min(n, s + PER);
        string l1(10, ' '), l2 = (s == 0 ? "  HEAD -> " : "        -> "), l3(10, ' ');
        for (int i = s; i < e; ++i) {
            l1 += center("#" + to_string(i), 9) + "   ";
            string box = "[" + center(to_string(v[i]->val), 5) + "|" + (v[i]->next ? "*" : "/") + "]";
            l2 += box + (i + 1 < n ? "-> " : "-> nullptr");
            auto it = marks.find(i);
            l3 += center(it == marks.end() ? "" : it->second, 9) + "   ";
        }
        cout << l1 << "\n" << l2 << "\n" << l3 << "\n";
    }
    cout << "  size = " << n << "    box = [ value | next ]   * = link to next node   / = nullptr\n";
}

static void listTable(const ds::SList& l) {
    cout << "  Link table:\n    head -> " << (l.head() ? "#0" : "nullptr") << "\n";
    int i = 0;
    for (const ds::Node* p = l.head(); p; p = p->next, ++i)
        cout << "    node #" << i << "  value=" << p->val << "  next -> "
             << (p->next ? "#" + to_string(i + 1) : string("nullptr")) << "\n";
}

// ---- stack (items bottom -> top; cap 0 = unbounded) ----
static string str(int v) { return to_string(v); }
static string str(char c) { return string(1, c); }
template <class T>
static vector<string> toItems(const vector<T>& v) {
    vector<string> r;
    for (const T& x : v) r.push_back(str(x));
    return r;
}

static void drawStack(const vector<string>& items, int cap) {
    int n = (int)items.size();
    cout << "\n";
    if (cap > 0) cout << "            free slots above: " << (cap - n) << " of " << cap << "\n";
    if (n == 0) {
        cout << "  TOP -> (nothing here - the stack is EMPTY, popping now = UNDERFLOW)\n";
        cout << "         +=========+\n         |  FLOOR  |\n         +=========+\n";
        return;
    }
    for (int i = n - 1; i >= 0; --i) {
        cout << "         +---------+\n";
        cout << "  " << (i == n - 1 ? "TOP -> " : "       ") << "|" << center(items[i], 9) << "|  [" << i << "]"
             << (i == 0 ? "  <- BOTTOM" : "") << "\n";
    }
    cout << "         +---------+\n";
    cout << "  size = " << n << (cap > 0 ? " / " + to_string(cap) : string("")) << "\n";
}

// ---- circular queue ----
static void drawQueue(const ds::CircularQueue& q, const map<int, string>& extra) {
    const int W = 7, CAP = q.capacity();
    cout << "\n  index  ";
    for (int i = 0; i < CAP; ++i) cout << center(to_string(i), W);
    cout << "\n  value  ";
    for (int i = 0; i < CAP; ++i) cout << "[" << center(q.occupied(i) ? to_string(q.at(i)) : ".", W - 2) << "]";
    cout << "\n         ";
    for (int i = 0; i < CAP; ++i) {
        string m;
        bool f = !q.empty() && i == q.frontIndex(), r = !q.empty() && i == q.rearIndex();
        if (f && r) m = "^F&R";
        else if (f) m = "^FRONT";
        else if (r) m = "^REAR";
        cout << center(m, W);
    }
    if (!extra.empty()) {
        cout << "\n         ";
        for (int i = 0; i < CAP; ++i) {
            auto it = extra.find(i);
            cout << center(it == extra.end() ? "" : it->second, W);
        }
    }
    cout << "\n         " << string(CAP * W - 1, '-') << "\n";
    cout << "         slot " << (CAP - 1) << " --wraps around--> slot 0   (circular)\n";
    cout << "  front index = " << q.frontIndex() << "   rear index = "
         << (q.empty() ? string("none") : to_string(q.rearIndex())) << "   size = " << q.size() << "/" << CAP
         << "   next enqueue slot = " << (q.full() ? string("none (full)") : to_string(q.nextSlot())) << "\n";
    cout << "  ( ^FRONT = dequeue here   ^REAR = last enqueued   [ . ] = free slot )\n";
}

// ############################################################################
//  C) QUESTS  (glue: menus + input -> ds:: operations -> narration)
// ############################################################################

// ---------------------------- 1) ARRAY -------------------------------------
static void arrayQuest() {
    ds::DynArray a(4);
    for (int v : {7, 3, 9}) a.append(v);
    // Show every step the structure reports:
    a.trace = [&](const ds::Step& s) {
        narrate(s.msg);
        if (s.frame) { drawArray(a, s.shown < 0 ? a.size() : s.shown, s.marks); pauseFrame(); }
    };

    title("THE VAULT OF CELLS  (Array / Vector)");
    narrate("A row of numbered cells. SIZE = cells in use, CAPACITY = cells that exist.");
    narrate("Insert/remove in the middle forces neighbours to shift. Fill it up to watch it grow!");
    drawArray(a, a.size(), {});
    while (true) {
        cout << "\n  --- Vault actions ---\n"
             << "   [1] Display    [2] Search\n"
             << "   [3] Insert at index    [4] Remove at index\n"
             << "   [0] Return to the crossroads\n";
        int c = askInt("  Your move: ", 0, 4);
        if (c == 0) return;
        if (c == 1) {
            drawArray(a, a.size(), {});
            gain(2);
        } else if (c == 2) {
            if (a.size() == 0) { narrate("The vault is empty - nothing to search."); continue; }
            int v = askValue("Value to search for: ");
            int idx = a.search(v);
            if (idx >= 0) {
                narrate("Found " + to_string(v) + " at index " + to_string(idx) + " after " +
                        to_string(a.lastComparisons) + " comparison(s).");
                gain();
            } else {
                banner(to_string(v) + " not found after " + to_string(a.lastComparisons) + " comparisons");
                gain(5);
            }
        } else if (c == 3) {
            int idx = askInt("Index to insert at (0.." + to_string(a.size()) + "): ", 0, a.size());
            int v = askValue("Value to insert: ");
            if (idx < a.size()) narrate("Making room: every element from index " + to_string(idx) + " onward slides right by one.");
            int shifts = a.insertAt(idx, v);
            narrate("Elements shifted: " + to_string(shifts) + (shifts == 0 ? "  (appending at the end is cheap!)" : ""));
            gain();
        } else if (c == 4) {
            if (a.size() == 0) { banner("EMPTY VAULT - nothing to remove"); continue; }
            int idx = askInt("Index to remove (0.." + to_string(a.size() - 1) + "): ", 0, a.size() - 1);
            int removed = 0;
            int shifts = a.removeAt(idx, removed);
            narrate("Elements shifted: " + to_string(shifts) + (shifts == 0 ? "  (removing the last element is cheap!)" : ""));
            gain();
        }
    }
}

// ------------------------- 2) LINKED LIST ----------------------------------
static void listQuest() {
    ds::SList l;
    for (int v : {4, 8, 15}) l.append(v);
    l.trace = [&](const ds::Step& s) {
        narrate(s.msg);
        if (s.frame) { drawList(l, s.marks); pauseFrame(); }
    };

    title("THE CHAIN OF NODES  (Singly Linked List)");
    narrate("Each node holds a value and a link to the NEXT node. HEAD points at the first.");
    narrate("The last node's link is nullptr. There is no index - you must walk the chain!");
    drawList(l, {});
    while (true) {
        cout << "\n  --- Chain actions ---\n"
             << "   [1] Display          [2] Search\n"
             << "   [3] Insert at front  [4] Insert at end   [5] Insert after location\n"
             << "   [6] Delete front     [7] Delete selected node   [8] Clear\n"
             << "   [0] Return to the crossroads\n";
        int c = askInt("  Your move: ", 0, 8);
        if (c == 0) return;
        switch (c) {
            case 1:
                drawList(l, {});
                listTable(l);
                gain(2);
                break;
            case 2: {
                if (l.size() == 0) { narrate("head is nullptr - the chain is empty."); break; }
                int v = askValue("Value to search for: ");
                int idx = l.search(v);
                if (idx >= 0) { narrate("Found " + to_string(v) + " at node #" + to_string(idx) + "."); gain(); }
                else { banner(to_string(v) + " not found"); gain(5); }
                break;
            }
            case 3: l.insertFront(askValue("Value to insert at front: ")); gain(); break;
            case 4: l.insertEnd(askValue("Value to insert at end: ")); gain(); break;
            case 5: {
                if (l.size() == 0) { banner("EMPTY LIST - nothing to insert after (use insert front/end)"); break; }
                int pos = askInt("Insert after node # (0.." + to_string(l.size() - 1) + "): ", 0, l.size() - 1);
                int v = askValue("Value to insert: ");
                l.insertAfter(pos, v);
                gain();
                break;
            }
            case 6: {
                int removed;
                if (!l.deleteFront(removed)) banner("UNDERFLOW - head is nullptr, nothing to delete");
                else gain();
                break;
            }
            case 7: {
                if (l.size() == 0) { banner("UNDERFLOW - head is nullptr, nothing to delete"); break; }
                int v = askValue("Value of the node to delete: ");
                if (l.deleteValue(v)) gain();
                else { banner(to_string(v) + " is not in the list"); gain(5); }
                break;
            }
            case 8: {
                if (l.size() == 0) { narrate("Already empty."); break; }
                int freed = l.clear();
                narrate("Cleared " + to_string(freed) + " node(s). head = nullptr.");
                gain();
                break;
            }
        }
    }
}

// ----------------------------- 3) STACK ------------------------------------
static const int STACK_CAP = 8;

static void stackReverseQuest() {
    string s = trim(prompt("  Enter a word or phrase to reverse (max 12 chars): "));
    if (s.empty()) { narrate("Silence. Nothing to reverse."); return; }
    if (s.size() > 12) s = s.substr(0, 12);
    ds::Stack<char> cs;  // unbounded
    cs.trace = [&](const ds::Step& st) {
        narrate(st.msg);
        if (st.frame) { drawStack(toItems(cs.items()), 0); pauseFrame(300); }
    };
    string out = ds::reverseString(s, cs);
    narrate("\"" + s + "\"  reversed is  \"" + out + "\"");
    gain(25);
}

static void stackBalancedQuest() {
    string e = trim(prompt("  Enter an expression, e.g. {[()]} or (a+b]: "));
    if (e.empty()) { narrate("An empty expression is trivially balanced."); return; }
    ds::Stack<char> cs;  // unbounded
    cs.trace = [&](const ds::Step& st) {
        narrate(st.msg);
        if (st.frame) { drawStack(toItems(cs.items()), 0); pauseFrame(350); }
    };
    ds::BalanceResult r = ds::checkBalanced(e, cs);
    banner(r.reason);
    if (!r.balanced) drawStack(toItems(cs.items()), 0);
    gain(r.balanced ? 25 : 15);
}

static void stackQuest() {
    ds::Stack<int> st(STACK_CAP);
    for (int v : {12, 34, 56}) st.push(v);

    title("THE TOWER OF PLATES  (Stack, LIFO)");
    narrate("Only the TOP plate can be touched: Last In, First Out.");
    narrate("Pop from an empty tower = UNDERFLOW. Push onto a full one (capacity " + to_string(STACK_CAP) + ") = OVERFLOW.");
    drawStack(toItems(st.items()), STACK_CAP);
    while (true) {
        cout << "\n  --- Tower actions ---\n"
             << "   [1] Push    [2] Pop    [3] Top (peek)\n"
             << "   [4] Empty?  [5] Size   [6] Display\n"
             << "   [7] Application: reverse a string\n"
             << "   [8] Application: balanced delimiters\n"
             << "   [0] Return to the crossroads\n";
        int c = askInt("  Your move: ", 0, 8);
        if (c == 0) return;
        if (c == 1) {
            if (st.full()) { banner("OVERFLOW - the tower is full!"); drawStack(toItems(st.items()), STACK_CAP); continue; }
            int v = askValue("Value to push: ");
            st.push(v);
            narrate("push(" + to_string(v) + ")");
            drawStack(toItems(st.items()), STACK_CAP);
            gain();
        } else if (c == 2) {
            int out;
            if (!st.pop(out)) { banner("STACK UNDERFLOW - cannot pop an empty stack"); drawStack(toItems(st.items()), STACK_CAP); continue; }
            narrate("pop() removed the TOP: " + to_string(out));
            drawStack(toItems(st.items()), STACK_CAP);
            gain();
        } else if (c == 3) {
            int t;
            if (!st.top(t)) banner("UNDERFLOW - top() on an empty stack has no answer");
            else narrate("top() = " + to_string(t) + "   (peek only: nothing is removed)");
            drawStack(toItems(st.items()), STACK_CAP);
            gain(2);
        } else if (c == 4) {
            narrate(string("empty() = ") + (st.empty() ? "true" : "false"));
            gain(2);
        } else if (c == 5) {
            narrate("size() = " + to_string(st.size()));
            gain(2);
        } else if (c == 6) {
            drawStack(toItems(st.items()), STACK_CAP);
            gain(2);
        } else if (c == 7) stackReverseQuest();
        else if (c == 8) stackBalancedQuest();
    }
}

// ----------------------------- 4) QUEUE ------------------------------------
static void queueQuest() {
    ds::CircularQueue q;
    for (int v : {21, 42, 63}) q.enqueue(v);
    const int LAST = q.capacity() - 1;

    title("THE TAVERN LINE  (Queue, FIFO, circular array)");
    narrate("Patrons join at the REAR and are served from the FRONT: First In, First Out.");
    narrate("Capacity is " + to_string(q.capacity()) + ". Indexes wrap from " + to_string(LAST) +
            " back to 0, so freed slots at the start get reused!");
    narrate("Tip: dequeue a few, then enqueue past slot " + to_string(LAST) + " to watch the WRAPAROUND.");
    drawQueue(q, {});
    while (true) {
        cout << "\n  --- Tavern actions ---\n"
             << "   [1] Enqueue   [2] Dequeue\n"
             << "   [3] Front     [4] Back (rear)\n"
             << "   [5] Empty?    [6] Size     [7] Display\n"
             << "   [0] Return to the crossroads\n";
        int c = askInt("  Your move: ", 0, 7);
        if (c == 0) return;
        if (c == 1) {
            if (q.full()) { banner("OVERFLOW - the line is full!"); drawQueue(q, {}); continue; }
            int v = askValue("Value to enqueue: ");
            auto r = q.enqueue(v);
            narrate("enqueue(" + to_string(v) + ") -> stored at index " + to_string(r.slot));
            if (r.wrapped) banner("WRAPAROUND: rear moved from index " + to_string(LAST) + " back to index 0");
            drawQueue(q, {{r.slot, "^NEW"}});
            gain();
        } else if (c == 2) {
            if (q.empty()) { banner("QUEUE UNDERFLOW - nobody is in line to dequeue"); drawQueue(q, {}); continue; }
            int fv = 0;
            q.front(fv);
            narrate("dequeue() serves the FRONT: " + to_string(fv) + " (index " + to_string(q.frontIndex()) + ")");
            drawQueue(q, {{q.frontIndex(), "^OUT"}});  // show who is leaving, then do it
            pauseFrame();
            auto r = q.dequeue();
            if (r.wrapped) banner("WRAPAROUND: front moved from index " + to_string(LAST) + " back to index 0");
            drawQueue(q, {});
            gain();
        } else if (c == 3) {
            int v;
            if (!q.front(v)) banner("UNDERFLOW - front() on an empty queue has no answer");
            else narrate("front() = " + to_string(v) + " (index " + to_string(q.frontIndex()) + ")");
            drawQueue(q, {});
            gain(2);
        } else if (c == 4) {
            int v;
            if (!q.back(v)) banner("UNDERFLOW - back() on an empty queue has no answer");
            else narrate("back() = " + to_string(v) + " (index " + to_string(q.rearIndex()) + ")");
            drawQueue(q, {});
            gain(2);
        } else if (c == 5) {
            narrate(string("empty() = ") + (q.empty() ? "true" : "false"));
            gain(2);
        } else if (c == 6) {
            narrate("size() = " + to_string(q.size()));
            gain(2);
        } else if (c == 7) {
            drawQueue(q, {});
            gain(2);
        }
    }
}

// ----------------------------- THE CROSSROADS -------------------------------
int main() {
    narrate("You are an apprentice wizard of memory. Four doors stand before you.");
    narrate("Each hides a data structure. Cast operations on it and watch what happens!");
    while (true) {
        cout << "\n";
        hr('*');
        cout << "  THE CROSSROADS        XP: " << g_xp << "   Level: " << (g_xp / 50 + 1) << "\n";
        hr('*');
        cout << "   [1] The Vault of Cells    - Array / Vector\n"
             << "   [2] The Chain of Nodes    - Singly Linked List\n"
             << "   [3] The Tower of Plates   - Stack\n"
             << "   [4] The Tavern Line       - Queue\n"
             << "   [9] Toggle animation pauses (currently " << (g_anim ? "ON" : "OFF") << ")\n"
             << "   [0] Leave the dungeon\n";
        int c = 0;
        while (true) {
            string s = trim(prompt("  Which door do you open? "));
            if (s == "0" || s == "1" || s == "2" || s == "3" || s == "4" || s == "9") { c = stoi(s); break; }
            cout << "  No such door. Choose 0-4 or 9.\n";
        }
        if (c == 0) break;
        if (c == 1) arrayQuest();
        else if (c == 2) listQuest();
        else if (c == 3) stackQuest();
        else if (c == 4) queueQuest();
        else if (c == 9) { g_anim = !g_anim; narrate(string("Animation pauses are now ") + (g_anim ? "ON." : "OFF.")); }
    }
    cout << "\n  You leave the dungeon with " << g_xp << " XP (level " << (g_xp / 50 + 1) << "). Farewell, wizard!\n";
    return 0;
}
