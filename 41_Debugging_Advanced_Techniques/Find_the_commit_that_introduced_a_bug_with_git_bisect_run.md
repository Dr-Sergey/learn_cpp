# Find the commit that introduced a bug with git bisect run

**Category:** Debugging Advanced Techniques  
**Standard:** Not version-specific  
**Reference:** <https://git-scm.com/docs/git-bisect>  

---

## Topic Overview

"It worked last month" is useful information. If you know one commit where the code worked and one where it does not, the commit that broke it can be found by **binary search**: test the commit in the middle, keep the half that contains the change, and repeat. `git bisect` does the bookkeeping, and `git bisect run` does the testing too, given a script that says whether a commit is good or bad.

The search needs about log2(N) tests for N commits: 10 for a thousand commits, 17 for a hundred thousand. That is often faster than reading the diff of a month of work, and it is precise. You end with the one commit that changed the behaviour, which usually contains a small diff and an explanation in its message.

What you need:

- A **good** and a **bad** commit (tags, hashes, `HEAD`, `main~200`).
- A **reproducible test**: a unit test, a script that runs the program on an input, or a performance threshold. It must give the same answer for the same commit every time.
- A way to **build** each commit. For C++ this is the slow part, so a build directory that is reused between steps (incremental builds) or `ccache` helps a lot.

---

## Self-Assessment

### Q1: Run an automated bisect on a real regression

This repository has eight commits. One of them, hidden among comment-only refactorings, breaks `median()` for even-sized inputs:

```cpp
// stats.hpp
#pragma once
#include <algorithm>
#include <vector>
// Median of a non-empty vector
inline double median(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    auto n = v.size();
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}
```

<!-- compile: needs `stats.hpp` from the previous block -->
```cpp
// test_stats.cpp
#include "stats.hpp"
#include <cstdio>
int main() {
    bool ok = median({3, 1, 2}) == 2 && median({4, 1, 3, 2}) == 2.5;
    std::puts(ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
```

The test script builds the test and runs it. It is kept out of version control (listed in `.gitignore`), so checking out old commits does not change or delete it:

```bash
#!/bin/sh
# bisect_test.sh - exit 0 = good, 1-127 except 125 = bad, 125 = skip this commit
clang++ -std=c++20 -o test_stats.exe test_stats.cpp || exit 125
./test_stats.exe
```

```bash
git bisect start HEAD $(git rev-list --max-parents=0 HEAD)   # bad, good
git bisect run sh bisect_test.sh
git bisect reset                                             # back to where you were
```

```text
Bisecting: 3 revisions left to test after this (roughly 2 steps)
[586767f7f34fd8ee348ffea709afddb4f3b6eb33] Refactor comments (3)
running  'sh' 'bisect_test.sh'
PASS
Bisecting: 1 revision left to test after this (roughly 1 step)
[ed1a6876b50ac11b4a73e925e64edbbf1b0b5ae4] Refactor comments (4)
running  'sh' 'bisect_test.sh'
FAIL
Bisecting: 0 revisions left to test after this (roughly 0 steps)
[b5fb14d8a63ab3daa8e95e504c8362fb9d7890cf] Simplify median for performance
running  'sh' 'bisect_test.sh'
FAIL
b5fb14d8a63ab3daa8e95e504c8362fb9d7890cf is the first bad commit
commit b5fb14d8a63ab3daa8e95e504c8362fb9d7890cf
Author: Demo <demo@example.com>

    Simplify median for performance

 stats.hpp | 2 +-
 1 file changed, 1 insertion(+), 1 deletion(-)
bisect found first bad commit
```

(Git 2.35; the `Date:` line is omitted.) Three test runs out of seven candidate commits identified the culprit, and its one-line diff shows the bug: the even case was "simplified" to `v[n / 2]`.

### Q2: What makes a bisect script reliable?

The exit code is the whole interface, so get it exactly right:

| Exit code | Meaning |
| --- | --- |
| 0 | This commit is good |
| 1-127, except 125 | This commit is bad |
| 125 | This commit cannot be tested: skip it |
| anything else | Abort the bisect |

Practical consequences:

- **Build failures should skip, not fail.** A commit that does not compile says nothing about the bug you are looking for. Map them to 125, as the script above does, or bisect will blame the first broken build.
- **Crashes must be mapped to "bad" explicitly.** A program killed by a signal exits with 128 + the signal number (139 for a segmentation fault), which *aborts* the bisect. Write `./test || exit 1`.
- **Test only the bug.** If other tests are broken in parts of the history, run just the one test case (`ctest -R median`, `--gtest_filter=Stats.Median`), not the whole suite.
- **Flaky tests ruin binary search.** One wrong answer sends the search into the wrong half and it confidently reports an innocent commit. Run a racy test several times inside the script (`for i in 1 2 3 4 5; do ./test || exit 1; done`), or fix the flakiness first.
- **Keep the script and any test data outside the tracked files**, or Git may delete or change them when it checks out older commits.

### Q3: How do you bisect a performance regression or a behaviour that is neither "good" nor "bad"?

Rename the states and let the script compare a measurement with a threshold:

```bash
git bisect start --term-old=fast --term-new=slow
git bisect slow HEAD
git bisect fast v2.3.0
git bisect run sh perf_test.sh      # exit 0 if the benchmark is under the threshold
```

The terms change only the words in Git's messages and commands (`git bisect fast`, `git bisect slow`), which helps avoid confusion when "new" behaviour is the desired one. For timing tests, build in release mode, repeat the measurement, and set the threshold halfway between the old and the new timings so noise cannot flip the answer.

Two more options help with real histories:

- `git bisect start --first-parent` (Git 2.29+) follows only the first parent of merge commits. On a project that merges feature branches, this finds the *merge* that introduced the bug, skipping the half-finished commits inside the branches.
- `git bisect skip` (by hand) or exit code 125 (from a script) handle stretches of history that cannot be built. If the culprit is among skipped commits, Git lists all candidates, as it does with "The first bad commit could be any of: ...".

---

## Notes

- `git bisect log` prints the decisions made so far, and `git bisect replay <file>` replays them, which lets you correct one wrong manual answer without starting again.
- Bisecting is not limited to your own code. The same technique finds the compiler version or dependency update that changed behaviour, by bisecting a list of versions in a script.
- A clean, reproducible build matters more than speed. A stale object file from a previous step can make a bad commit look good; when in doubt, let the script do a clean build of the files involved.
- Small, focused commits make bisect results more useful: "the bug is in this 5-line change" beats "the bug is somewhere in this 3,000-line merge".
