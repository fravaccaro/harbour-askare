---
layout: default
title: Lists and tasks
parent: Using Askare
nav_order: 2
---

# Lists and tasks

Askare opens on a list of tasks. Swipe left from it to reach the **Lists** page, which chooses what that list holds.

## The views

Above the task lists of the server sit views that read across all of them:

* **All** - every task, the completed ones after the open ones and the cancelled ones last
* **Current** - what is open and either due today or earlier, or carries no due date at all
* **Today** - what is still open and either due today or starting today. Overdue work stays in Current, and so does a task with no due date, unless that task starts today
* **Important** - tasks with high priority
* **Completed** - everything no longer open: finished tasks, and cancelled ones in a section of their own

A repeating task counts at the occurrence it has reached rather than at the date the series began, so it appears in Current and Today on the day that occurrence falls due; see [Viewing and editing](editing).

## Smart lists

A search worth returning to can be kept by name. Once there is something to keep - words in the field, a filter, or both - **Save as smart list** in the search page's pulley menu asks for a name, offering the words searched for as one, and files the search under it. What is saved is the whole search: the words and the filters that were on, together.

Saved searches stand in a **Smart lists** section of their own on the Lists page, between the views above and the task lists of the server, each with the number of tasks it keeps. Choosing one shows what the search showed: every list, at every depth, finished and cancelled tasks included, narrowed by the words and the filters it holds. The section only appears once something has been saved.

Press and hold a smart list for **Edit** and **Delete**, the delete waiting behind a remorse timer. **Edit** opens the search the set was saved from: its words are in the field, its filters are on, and the filter panel is already out, so what it holds can be read rather than guessed at. The page is headed **Edit smart list**. Narrow it, widen it, or clear it down to something else the way a fresh search is set up; **Update smart list** in the pulley menu then writes the change over the set it opened on, under the name it already has, and leaves the page. The name is not edited from there. The same editor is reachable from **Edit smart list** in the task list's pulley menu while that set is the view on show.

Deleting the one on show leaves the task list on All. Smart lists are kept on the device rather than on the server, so they are yours alone and they outlive a sign-out.

## Tags

Last on the page stands a **Tags** section, one row per tag in use, with the number of tasks still open under it. The section only appears once something carries a tag. Choosing a tag shows every task wearing it, from any list and at any depth, so a tagged subtask stands beside the rest rather than behind its parent. The view holds open and finished tasks alike, and answers the two settings below just as All does.

Tags are kept on the task itself, as its categories on the server, so they match what the Nextcloud web interface shows. See [Viewing and editing](editing) for putting them on a task.

Above them stand the task lists the server keeps, each with the colour you gave it in Nextcloud and the number of tasks still open in it. Choosing one narrows the task list to it.

All and the view of one list count a subtask behind its parent; Current, Today and Completed lay every task out flat, so a subtask due or starting today is not hidden under a parent that is not.

**Show completed tasks**, on the settings page, decides whether All and the view of one list keep finished tasks in sight. It is on to begin with. Turning it off leaves only open tasks there; the Completed view still shows them all.

**Default list**, on the settings page, chooses what Askare opens on when it starts: All, one of the views above, a smart list, or one of the task lists of the server. The task list follows as soon as a choice is made, and All is the default. Deleting the smart list it names, or a task list the server no longer has, leaves it on All rather than naming nothing.

## Cancelled tasks

A task whose status is **Cancelled** asks for nothing further, so it counts as neither open nor done. It stays out of Current, Today, Important and the **To do** group, and the counts beside All and beside each list pass over it. The **Completed** view always keeps it, though, in a **Cancelled** section below the finished tasks, so cancelled work is never lost from sight.

**Show cancelled tasks**, on the settings page, decides whether All and the view of one list show them as well. It is off to begin with, so a cancelled task shows only under Completed. Turning it on gathers them into a **Cancelled** section at the foot of those lists too.

**Sorting**, on the settings page, chooses the default order: **Due date** or **Start date** (**Earliest first** / **Latest first**), **Priority** (**Highest first** / **Lowest first**), **Name** (**A to Z** / **Z to A**) or **Nextcloud order** (**Normal order** / **Reverse order**). Missing dates and priorities always trail. The sections stay fixed, so the order applies inside To do, Completed and Cancelled. A smart list can save an order of its own; see [Filters](#filters).

Wherever it appears, a cancelled task reads as struck through and muted. That is what tells it apart from a finished one, which is struck through but keeps its usual colour and a ticked box. A cancelled row carries no done box, and press and hold offers only **Edit** and **Delete**, because a cancelled task is not work waiting to be finished. It opens like any other, and **Edit** is where its status goes back to something open.

## The task list

Tasks are grouped under **To do**, **Completed** and, where they are shown, **Cancelled**. Within a group, the default order is due date, with undated tasks last; the settings page can change that to start date, priority or name. A row shows the title, the due date and time if the task has one, a repeat mark if it repeats, an alarm mark if it carries a reminder, and how many of its subtasks are done. In the views that mix lists, a coloured bar on the left says which list a task belongs to.

Tap the switch on a row to mark a task done or open again. Tap the rest of the row to open the task. Press and hold for **Edit**, **Complete repeating task** on a repeating task, and **Delete**; deleting a task with subtasks says how many tasks will go. **Complete repeating task** waits behind a remorse timer, then stops the series at the occurrence it has reached; see [Viewing and editing](editing).

The pulley menu offers **Refresh**, **Search** and **New task**. A new task started here lands in the list currently shown, or can be moved to another one in the editor.

## Searching

**Search** in the pulley menu opens its own page, with the field ready to type in and every task already listed, whichever view it was opened over. Typing looks through every task in every list, including subtasks and tasks that are finished or cancelled, matched without regard to case against the title, the notes, the location and the tags. A matching subtask shows on its own, with the parent it belongs to named under it. The view you came from plays no part. When nothing matches, the page says so. Going back clears the search, and the list is as it was. A task opened from a result keeps the search underneath, so coming back to it finds the same matches.

### Filters

**Filters** under the search field slides out a panel of filters. The line turns highlighted and counts them, **Filters (2)**, once any filter is on. Each one is optional, and the results narrow as soon as a filter is set, even with the field empty. Where a filter offers several choices, a task matches any one of them; across filters, every filter that is set must match.

- **Status**, **List** and **Priority** each open a list of toggles, so more than one choice can be on at once.
- **Subtasks** keeps every row, only top-level tasks, or only subtasks. It is saved with the smart list, so a saved view can read like a list or like a flat search.
- **Tags** lays the tags already in use out as chips, the ones the task editor offers. A tap puts a tag in the filter and another takes it out, and several can be on at once.
- **Completion** sets a percentage, then **At least** or **At most** keeps tasks at or above, or at or below, that mark.
- **Start within** and **Due within** keep tasks whose start or due day falls in the span you pick - **Today**, **This week** or **This month** - finished and cancelled ones included. The week and the month are calendar ones and hold whole, so a day already past this week counts as much as one still to come, and a task with no such day falls in no span at all. **Any** leaves that filter off.
- **Start date** and **Due date** are set apart from each other, each matching on, before or after the day you pick.
- **Repeats** keeps tasks that do, or do not, repeat. The rule is read from the task itself, so a repeating task made in Nextcloud is found here as well.
- **Reminder set** keeps tasks that do, or do not, carry a reminder.

### Sorting

Choose **Nextcloud order** and **Normal order** to follow the manual positions set in Nextcloud Tasks within each status section. Tasks without a position use their creation time. To rearrange tasks, move them in Nextcloud and sync Askare. Reversing the display leaves the server order unchanged.

At the foot of the panel, **Sorting** chooses the order of the results: **App default**, **Due date**, **Start date**, **Priority**, **Name** or **Nextcloud order**, paired with **Earliest first** / **Latest first**, **Highest first** / **Lowest first**, **A to Z** / **Z to A** or **Normal order** / **Reverse order** to match the chosen field. App default follows the settings page; any other choice counts as a filter and is saved with the smart list. Missing dates and priorities stay last in both directions.

**Clear filters** empties the panel and returns sorting to **App default**. Leaving the search page clears the filters along with the text; a search worth keeping is saved as a [smart list](#smart-lists) first.

On the Lists page the pulley menu leads to **About**, **Settings** and **Refresh**. About shows the version, donations, translations, and the licence.

## The cover

The cover shows the name of the current view and the first of its tasks, struck through once they are done. Its two actions add a task and sync. When nobody is signed in it says so instead.
