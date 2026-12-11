---
name: mx-gh-pr
description: >
  Use this skill when the user says open a PR, create a pull request, make a PR, or submit this work
  as a PR.
argument-hint: "<prompt>"
disable-model-invocation: false
user-invocable: true
llm-edit: false
---
# /mx-gh-pr

Use `<prompt>` and your context to understand what the PR is about.

## Git Safety

- When using `gh` for GitHub interactions, always use `--repo` flag.
- Always run local git as `git -C <path>`.

## Issue Search

Search the issues for ones that this PR would close or is related to. Make a list of issues it
closes and related issues. It might also be related to other PRs.

## {{what}} (Writing the PR description)

The title should be lowercase and start with one keyword, e.g.

- build: mx from source using cmake
- chore: clean up stale code comments
- docs: add a new ai skill
- feat: round-trip single-number time signatures

No special characters other than dashes. Approximately like this for the title
`^(?=.{1,71}$)[a-z]+:(?:[a-z0-9 -]*)$`

Look at the labels on GitHub and choose the ones that fit best, apply them to the PR (not `approved`
or `do-not-merge`, those are added later, usually by a human).

May sure a human who does not have your context can read and understand the description. Explain how
things work, what changes were made and why. Organize the structure to first give background to
someone who might not understand the code that has been modified. Then explain the problem or
feature that needed to be fixed or was missing. Then explain the implementation, again having mercy
on the human who may have trouble understanding this.

The total size of {{what}} should be reasonable. Half a page for most PRs. If the PR is truly
complex or massive you can go beyond this to make sure it is comprehensible.

## Template

```markdown
## AI Summary

{{what}}

## Testing

- [x] `make test`
- [x] `ran custom fuzzer`
- [x] `make check`

## References

- Closes #123
- Progresses #456
- Needs webern/mx#789

`mx pr skill version: 2`
```

Note that `Closes` and `Fixes` are special, these should only be used if the issue can really be
closed.

## We Hate your Harness Auto-Crap

Some harness, such as Claude Code add `Co-Authored-By` to commit messages. This is forbidden in the
`mx` repo. Remove these from commit messages before opening a PR. Double check your commits.

Also, some harnesses will intercept and add garbage that I don't want to the PR description,
comments, etc. such as a trailer with a robot emoji or an attribution to the harness or model. I do
not want these automatic additions. You need to read back what you have posted to make sure it is
not there. If it is, you should make an edit to remove it. If, after editing, you are unable to
remove it, flag this to the user so they know about your inability to write a clean PR description.

## Please Unwrap

Formatting note: hard-wrapped markdown text does not render correctly in GitHub comments and PR
descriptions. Unwrap what posting on GitHub even though elsewhere the users tend to wrap their
markdown.
