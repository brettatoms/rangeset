//! The marker tree from the fresh editor. At an insertion, both ends of a marker
//! move, or neither does.
//!
//! marker_tree.rs is licensed under GPL-2.0, so a program that contains the
//! compiled result is too. It's not part of the rangeset library.
#![allow(dead_code)]

#[path = "../../../build/compare/fresh/marker_tree.rs"]
mod marker_tree;

use marker_tree::IntervalTree;
use std::ffi::c_void;

#[no_mangle]
#[allow(non_upper_case_globals)]
pub static adapter_uses_lines: i32 = 0;

#[repr(C)]
pub struct BenchRange {
    start: i64,
    end: i64,
    id: u32,
}

struct Set {
    tree: IntervalTree,
    ids: Vec<u64>,        // From the benchmark's IDs.
    bench_ids: Vec<u32>,  // From the tree's IDs, which count up from the first.
    first: Option<u64>,
}

fn set<'a>(p: *mut c_void) -> &'a mut Set {
    unsafe { &mut *(p as *mut Set) }
}

#[no_mangle]
pub extern "C" fn adapter_new(max_ids: u32) -> *mut c_void {
    let set = Set {
        tree: IntervalTree::new(),
        ids: vec![0; max_ids as usize],
        bench_ids: Vec::with_capacity(max_ids as usize),
        first: None,
    };
    Box::into_raw(Box::new(set)) as *mut c_void
}

#[no_mangle]
pub extern "C" fn adapter_free(p: *mut c_void) {
    drop(unsafe { Box::from_raw(p as *mut Set) });
}

#[no_mangle]
pub extern "C" fn adapter_clear(p: *mut c_void) {
    let s = set(p);
    s.tree = IntervalTree::new();
    s.bench_ids.clear();
    s.first = None;
}

#[no_mangle]
pub extern "C" fn adapter_add(p: *mut c_void, id: u32, start: i64, end: i64, flags: u32) {
    let s = set(p);
    let new = if flags & 1 != 0 {
        s.tree.insert(start as u64, end as u64)
    } else {
        s.tree.insert_left_gravity(start as u64, end as u64)
    };
    s.first.get_or_insert(new);
    s.ids[id as usize] = new;
    s.bench_ids.push(id);
}

#[no_mangle]
pub extern "C" fn adapter_remove(p: *mut c_void, id: u32) {
    let s = set(p);
    assert!(s.tree.delete(s.ids[id as usize]));
}

#[no_mangle]
pub extern "C" fn adapter_edit(p: *mut c_void, start: i64, old_n: i64, new_n: i64) {
    let s = set(p);
    if old_n > 0 {
        s.tree.adjust_for_edit(start as u64, -old_n);
    }
    if new_n > 0 {
        s.tree.adjust_for_edit(start as u64, new_n);
    }
}

#[no_mangle]
pub extern "C" fn adapter_query(
    p: *mut c_void,
    start: i64,
    end: i64,
    out: *mut BenchRange,
) -> usize {
    let s = set(p);
    let found = s.tree.query(start as u64, end as u64);
    for (i, marker) in found.iter().enumerate() {
        let range = BenchRange {
            start: marker.interval.start as i64,
            end: marker.interval.end as i64,
            id: s.bench_ids[(marker.id - s.first.unwrap()) as usize],
        };
        unsafe { out.add(i).write(range) };
    }
    found.len()
}
