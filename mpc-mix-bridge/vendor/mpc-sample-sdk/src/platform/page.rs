//! What the Sample page is currently showing.
//!
//! Two questions decide most of a mod's behaviour: is the Sample page the visible
//! screen, and is it in chop mode?  Both are answered by the page's own
//! predicate, not by guessing from state the mod tracks itself.

use crate::image;
use core::sync::atomic::{AtomicUsize, Ordering};

/// The Sample page's vtable, as an offset from the image base.
pub const SAMPLE_PAGE_VTABLE: usize = crate::firmware::SAMPLE_PAGE_VTABLE.offset;
/// `[screen + 0x1ee0]` is the chop-mode view the predicate takes.
const CHOP_VIEW: usize = image::abi_offset(0x1ee0, 0x2140);
/// The app's predicate for "this view is in chop mode".
const CHOP_PREDICATE: usize = crate::firmware::CHOP_PREDICATE.offset;

/// The Sample page the mod last painted.  It keeps its exported name because the
/// device tests find the page through it.
#[unsafe(no_mangle)]
pub static g_screen: AtomicUsize = AtomicUsize::new(0);

/// The sample page the mod last painted, or zero.
#[must_use]
pub fn screen() -> usize {
    g_screen.load(Ordering::Acquire)
}

/// Record the sample page the paint hook just saw.
pub(crate) fn set_screen(screen: usize) {
    g_screen.store(screen, Ordering::Release);
}

/// Whether `screen` is a Sample page.
#[must_use]
pub fn is_sample_page(screen: usize) -> bool {
    screen != 0
        && image::read_pointer(screen)
            .is_some_and(|vtable| vtable == image::base() + SAMPLE_PAGE_VTABLE)
}

#[cfg(feature = "firmware-1-4")]
pub(crate) const FILE_SELECT_VTABLE: usize = 0x076f1a70;

/// Whether this is the native file browser.
#[cfg(feature = "firmware-1-4")]
#[must_use]
pub fn is_file_select(component: usize) -> bool {
    image::read_pointer(component) == Some(image::base() + FILE_SELECT_VTABLE)
}

/// Resolve the Sample page owned by the display painting the file browser.
#[cfg(feature = "firmware-1-4")]
#[must_use]
pub fn sample_page_behind_browser(browser: usize) -> Option<usize> {
    const DISPLAY_VTABLE: usize = 0x076ee450;
    // JUCE Component::parentComponent and AC50Display's childComponentList.
    const PARENT: usize = 0x18;
    const CHILDREN: usize = 0x40;
    const CHILD_COUNT: usize = 0x4c;

    let base = image::base();
    if !is_file_select(browser) {
        return None;
    }
    let display = image::read_pointer(browser.checked_add(PARENT)?)?;
    if image::read_pointer(display)? != base + DISPLAY_VTABLE {
        return None;
    }
    let children = image::read_pointer(display + CHILDREN)?;
    let count = image::read_u32(display + CHILD_COUNT)? as usize;
    if children == 0 || count > 64 {
        return None;
    }
    (0..count)
        .filter_map(|index| image::read_pointer(children.checked_add(index * 8)?))
        .find(|&child| {
            is_sample_page(child) && image::read_pointer(child + PARENT) == Some(display)
        })
}

/// Whether the Sample page is visible and showing a sample.
///
/// # Safety
/// `screen` must be a live native page on its owning UI thread.
#[must_use]
pub unsafe fn visible(screen: usize) -> bool {
    if !is_sample_page(screen) {
        return false;
    }
    // SAFETY: `base + CHOP_PREDICATE` is the page's own predicate.
    unsafe { image::int_of_pointer(image::base() + CHOP_PREDICATE, screen) != 0 }
}

/// Whether the Sample page is in chop mode.
///
/// # Safety
/// `screen` must be a live native page on its owning UI thread.
#[must_use]
pub unsafe fn chop_mode(screen: usize) -> bool {
    if !is_sample_page(screen) {
        return false;
    }
    // SAFETY: same predicate, applied to the page's chop view.
    unsafe {
        image::int_of_pointer(
            image::base() + CHOP_PREDICATE,
            screen.wrapping_add(CHOP_VIEW),
        ) != 0
    }
}

#[cfg(test)]
mod tests {
    use super::{CHOP_VIEW, chop_mode, screen, set_screen, visible};

    #[test]
    fn a_null_screen_is_never_a_sample_page() {
        // SAFETY: null is rejected without native calls.
        assert!(!unsafe { visible(0) });
        // SAFETY: null is rejected without native calls.
        assert!(!unsafe { chop_mode(0) });
        assert_eq!(CHOP_VIEW, crate::image::abi_offset(0x1ee0, 0x2140));
    }

    #[test]
    fn the_last_painted_screen_is_read_back() {
        set_screen(0x1234);
        assert_eq!(screen(), 0x1234);
        set_screen(0);
    }
}
