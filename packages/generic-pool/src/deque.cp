// DoublyLinkedList, DoublyLinkedListIterator, Deque, and DequeIterator
// Ported from lib/DoublyLinkedList.js, lib/DoublyLinkedListIterator.js,
// lib/Deque.js, and lib/DequeIterator.js
const std = @import("std");

pub struct ListNode<T> {
    data: T,
    prev: usize?,
    next: usize?,
    alive: bool,
}

/// Arena-backed doubly linked list with O(1) insert/remove at both ends and slot recycling.
pub struct DoublyLinkedList<T> {
    allocator: std.mem.Allocator,
    nodes: std.ArrayList(ListNode<T>),
    free_slots: std.ArrayList(usize),
    head_idx: usize?,
    tail_idx: usize?,
    count: usize,

    pub static fn init(allocator: std.mem.Allocator): DoublyLinkedList<T> {
        return DoublyLinkedList<T>{
            allocator: allocator,
            nodes: .empty,
            free_slots: .empty,
            head_idx: null,
            tail_idx: null,
            count: 0,
        };
    }

    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.free_slots.deinit(_.allocator);
        _.head_idx = null;
        _.tail_idx = null;
        _.count = 0;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn allocNode(*_, item: T): !usize {
        if (_.free_slots.items.len > 0) {
            const idx = _.free_slots.pop().?;
            _.nodes.items[idx] = ListNode<T>{
                data: item,
                prev: null,
                next: null,
                alive: true,
            };
            return idx;
        }
        const idx = _.nodes.items.len;
        _.nodes.append(_.allocator, ListNode<T>{
            data: item,
            prev: null,
            next: null,
            alive: true,
        })?;
        return idx;
    }

    /// Inserts a new node at the front (head) of the list.
    pub fn insertBeginning(*_, item: T): !usize {
        const idx = _.allocNode(item)?;
        if (old_head := _.head_idx) {
            _.nodes.items[idx].next = old_head;
            _.nodes.items[old_head].prev = idx;
            _.head_idx = idx;
        } else {
            _.head_idx = idx;
            _.tail_idx = idx;
        }
        _.count += 1;
        return idx;
    }

    /// Inserts a new node at the back (tail) of the list.
    pub fn insertEnd(*_, item: T): !usize {
        const idx = _.allocNode(item)?;
        if (old_tail := _.tail_idx) {
            _.nodes.items[idx].prev = old_tail;
            _.nodes.items[old_tail].next = idx;
            _.tail_idx = idx;
        } else {
            _.head_idx = idx;
            _.tail_idx = idx;
        }
        _.count += 1;
        return idx;
    }

    /// Removes the node at `idx` from the list and returns its payload.
    pub fn removeAt(*_, idx: usize): T? {
        if (idx >= _.nodes.items.len || !_.nodes.items[idx].alive) return null;
        const node = _.nodes.items[idx];
        if (p := node.prev) {
            _.nodes.items[p].next = node.next;
        } else {
            _.head_idx = node.next;
        }
        if (n := node.next) {
            _.nodes.items[n].prev = node.prev;
        } else {
            _.tail_idx = node.prev;
        }
        _.nodes.items[idx].prev = null;
        _.nodes.items[idx].next = null;
        _.nodes.items[idx].alive = false;
        _.count -= 1;
        _.free_slots.append(_.allocator, idx) catch {};
        return node.data;
    }

    pub fn peekHead(): T? {
        if (h := _.head_idx) {
            return _.nodes.items[h].data;
        }
        return null;
    }

    pub fn peekTail(): T? {
        if (t := _.tail_idx) {
            return _.nodes.items[t].data;
        }
        return null;
    }

    pub fn removeHead(*_): T? {
        if (h := _.head_idx) {
            return _.removeAt(h);
        }
        return null;
    }

    pub fn removeTail(*_): T? {
        if (t := _.tail_idx) {
            return _.removeAt(t);
        }
        return null;
    }

    pub fn clear(*_) {
        _.nodes.clearRetainingCapacity();
        _.free_slots.clearRetainingCapacity();
        _.head_idx = null;
        _.tail_idx = null;
        _.count = 0;
    }

    pub fn iterator(*_): DoublyLinkedListIterator<T> {
        return DoublyLinkedListIterator<T>.init(_, false);
    }

    pub fn reverseIterator(*_): DoublyLinkedListIterator<T> {
        return DoublyLinkedListIterator<T>.init(_, true);
    }
}

/// Forward or reverse cursor over a `DoublyLinkedList<T>`.
pub struct DoublyLinkedListIterator<T> {
    list: *const DoublyLinkedList<T>,
    cursor: usize?,
    reverse: bool,
    started: bool,

    pub static fn init(list: *const DoublyLinkedList<T>, reverse: bool): DoublyLinkedListIterator<T> {
        return DoublyLinkedListIterator<T>{
            list: list,
            cursor: null,
            reverse: reverse,
            started: false,
        };
    }

    pub fn next(*_): T? {
        if (!_.started) {
            _.started = true;
            _.cursor = if (_.reverse) _.list.tail_idx else _.list.head_idx;
        } else if (cur := _.cursor) {
            _.cursor = if (_.reverse) _.list.nodes.items[cur].prev else _.list.nodes.items[cur].next;
        }
        if (cur := _.cursor) {
            if (_.list.nodes.items[cur].alive) {
                return _.list.nodes.items[cur].data;
            }
        }
        return null;
    }

    pub fn nextIndex(*_): usize? {
        if (!_.started) {
            _.started = true;
            _.cursor = if (_.reverse) _.list.tail_idx else _.list.head_idx;
        } else if (cur := _.cursor) {
            _.cursor = if (_.reverse) _.list.nodes.items[cur].prev else _.list.nodes.items[cur].next;
        }
        if (cur := _.cursor) {
            if (_.list.nodes.items[cur].alive) {
                return cur;
            }
        }
        return null;
    }
}

/// Double-ended queue wrapping `DoublyLinkedList<T>` (mirrors npm/generic-pool Deque).
pub struct Deque<T> {
    list: DoublyLinkedList<T>,

    pub static fn init(allocator: std.mem.Allocator): Deque<T> {
        return Deque<T>{
            list: DoublyLinkedList<T>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.list.deinit();
    }

    pub fn len(): usize {
        return _.list.len();
    }

    pub fn isEmpty(): bool {
        return _.list.isEmpty();
    }

    /// Removes and returns the element at the front (head) of the deque.
    pub fn shift(*_): T? {
        return _.list.removeHead();
    }

    /// Removes and returns the element at the back (tail) of the deque.
    pub fn pop(*_): T? {
        return _.list.removeTail();
    }

    /// Appends an element to the back (tail) of the deque.
    pub fn push(*_, item: T): !void {
        * = _.list.insertEnd(item)?;
    }

    /// Prepends an element to the front (head) of the deque.
    pub fn unshift(*_, item: T): !void {
        * = _.list.insertBeginning(item)?;
    }

    pub fn head(): T? {
        return _.list.peekHead();
    }

    pub fn tail(): T? {
        return _.list.peekTail();
    }

    pub fn clear(*_) {
        _.list.clear();
    }

    pub fn iterator(*_): DoublyLinkedListIterator<T> {
        return _.list.iterator();
    }

    pub fn reverseIterator(*_): DoublyLinkedListIterator<T> {
        return _.list.reverseIterator();
    }
}
