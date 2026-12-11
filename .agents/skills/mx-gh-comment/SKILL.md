---
name: mx-gh-comment
description: >
  Use this whenever you comment on or reply to an mx GitHub pull request, including review comments.
  Also for commenting on GitHub issues.
argument-hint: "<pr-number> [repo-slug] [findings or context]"
disable-model-invocation: false
user-invocable: true
---
# /mx-gh-comment

When posting comments on GitHub PRs, whether with `gh` or any other tool, make yourself distinct
from human authors by putting your markdown inside of a quotation block that starts with AI, like
this:

> AI
> 
> ## Headings are Ok in Quoted Markdown!

> Normal text can be written here.
> 
> ```
> /// Code examples are always helpful and fine in quoted markdown too!
> ```

## Findings

When posting audit or review findings on a PR, they MUST be filed as a code review. If you simply
comment on the PR it is a mess, there is no reply button or resolve button. It sucks. Post findings
in a code review.

When writing findings up, do not be arrogant and assume you know the answer. Your findings should
hedge with "I think", "Could we", "Should we", that sort of thing. You could be wrong, don't be an
ass.

Example:

> AI
> 
> Are we sure this is right? Does the frobulator need to be disangulated before destruction? Won't
> this cause absolition resulting in a collapse of the service thread?

Very bad:

> AI
> 
> The frobulator must be disangulated before absolution or it will not frot the beriguiles,
> resulting in a collapse of the service thread.

What if you're wrong? See how arrogant and cold that sounds?

## Fixes

When you are replying to a request for change on a PR, include the link to the push that fixed it,
explain the fix, and if it is really for sure fixed, resolve the comment that requested the change:

> AI
> 
> Fixed in [abcdef0](https://github.com/etc)
> 
> Describe the fix, especially if it was complicated.

## Unwrap Your Markdown

GitHub does not handled hard-wraps in markdown correctly, so do not use hard wrapping (unnecessary
newlines) when posting on GitHub
