---
layout: default
title: Viewing and editing
parent: Using Askare
nav_order: 3
---

# Viewing and editing

## The task

Opening a task always shows its status, reading **No status** when it has none. Its priority, when it starts and when it is due, the reminder it carries, where it is, the URL it links to, the tags it wears and the notes each show only when set, so a task carries just the fields it has. The URL is a link that opens in the browser, and tags show as chips on a row of their own. How far along the task is, and its subtasks with a count of the ones already done, follow. Tapping a subtask opens it like any other task, with the same fields again however deep it sits; press and hold offers **Edit**, **Mark done** and **Delete**, as a row of the task list does.

The pulley menu holds **Edit**, **Mark done**, **Add subtask** and **Delete**. For a repeating task the second reads **Complete this occurrence**, or **Reopen last occurrence** once that one is done.

## Editing

The editor takes:

* **List** - for a task that stands on its own, whether it is being created or edited; choosing another list moves the task there
* **Name**
* **Completion** - from 0 to 100 percent in steps of 5; 100 marks the task done
* **Status** - No status, Needs action, In process, Completed or Cancelled; it moves with Completion, so marking a task done sets it Completed and dropping the bar below full sends a completed task back to in process. **No status** clears it, leaving the task without a state at all, the way a task created on the Nextcloud side starts out
* **Priority** - 1 to 4 high, 5 medium, 6 to 9 low, 0 none
* **Start** and **Due** - a date each, with a time of day that must be set; picking a date fills in a time you can then adjust
* **Reminder** - see [Reminders](reminders); a due date is needed first
* **Location** - a place in plain words
* **URL** - a link, opened in the browser from the task view
* **Tags** - see below
* **Notes**

A task may not start after it is due; the editor says so and refuses to save until one of the two dates moves. A date must carry a time of day, so the editor refuses to save a date left without one, as a task first made all-day on the Nextcloud side arrives. **Clear start date** and **Clear due date** remove a date again, and clearing the due date clears the reminder with it.

## Repeating tasks

A task that repeats says so on its page, under **Repeats**, with the rule read back as words: *Every 2 weeks on Monday, 10 times*. The row in the task list carries a small repeat mark beside its due line, so a repeating task can be picked out in a search or a smart list as well.

**Repeat** in the editor opens the rule. Choose **Never**, **Daily**, **Weekly**, **Monthly** or **Yearly**, then how often it repeats and, for a weekly rule, the days it falls on. **Ends** leaves the series open, stops it on a date, or after a number of occurrences. A rule starts from the task's start date, or its due date when it has no start, so the day already chosen is the one a new weekly or monthly rule uses. A new task with neither date gets the current day and time as its start when a repeat is chosen. Choosing **Never** removes the rule and the occurrences that were kept for it, and leaves the task at the date it has now.

A rule Askare cannot read, or one it can read but cannot edit without losing a part of it - an ordinal weekday, a set position, or a day or month on a frequency that has no place for it - shows as **Custom repeat rule**. The task keeps its dates and can still be finished and edited, but the rule itself is changed in Nextcloud or wherever it was made; Askare leaves it alone rather than replacing it with an empty one.

Marking a repeating task done from its switch finishes the occurrence it stands at and moves the task on to the next: the dates step forward, and the occurrence just done is kept in the file as one of its own, so it is still there in Nextcloud. Tapping the switch on the task again puts that last occurrence back. The task list shows the occurrence the series has reached, so the row carries the date it is next due rather than the day the series began.

The task page also offers **Complete repeating task** under the pulley. It waits behind a remorse timer, then stops the series at the occurrence it has reached: the task closes, no later occurrence is due, and the occurrences already finished stay in the task history. The rule itself is kept, so **Reopen repeating task** puts the task back at the occurrence it stopped on; future exceptions return with it. Once the last occurrence of a series is done - its **until** day has passed or its **count** is used up - the task closes like any finished one.

## Sharing into Askare

Text and links from other apps become tasks. Select a passage, or use the share button on a page in the browser, and pick **Askare**, listed as **New task**. The editor opens on a new task in the list you were last looking at, with what arrived already filled in: a link goes into **URL** under the name the sender was showing it under, and shared text becomes the **Name**, with the whole passage in the **Notes** when it runs past a single line.

Nothing is saved on the way in. What another app sent is yours to read, change or abandon first, so the task exists once you save it, as one typed by hand does. Sharing works whether or not Askare is already open; if the app has yet to be signed in, it says so and the share is dropped.

## Tags

A task carries as many tags as you like. The editor shows them as chips: tap one to take it off, or write a name in **New tag** and confirm to add it. Under the field stand the tags already used on other tasks that this one does not wear yet, and a tap adds one, so the same spelling comes back instead of a near miss. A name is kept once however it is capitalised, and a blank one is ignored.

Tags are the **categories** of the task on the server, so they are the same tags the Nextcloud web interface shows, and a tag written there arrives on the next sync. The Lists page gathers them; see [Lists and tasks](lists).

## Notes in Markdown

Notes are written as plain text and shown with their Markdown applied: headings, bulleted and numbered lists, block quotes, horizontal rules, links, `code`, **bold** and *italic*. A link in the notes opens in the browser. The text itself stays Markdown, so the notes read the same way in the Nextcloud web interface.

## Subtasks

**Add subtask** creates a task under the one being read, in the list of its parent, because a server resolves the relation between the two by an identifier that is unique only within one list. The task list counts the subtasks of a task on its row, and the Current, Today and Completed views show subtasks in their own right rather than behind their parent.

Deleting a task deletes its subtasks with it; the confirmation says how many tasks that is.

Moving a task to another list takes its subtasks along. Moving a subtask to another list, on the other hand, turns it into a task of its own: it can no longer point at the parent it leaves behind, for the same reason a subtask stays in its parent's list to begin with. Its own subtasks, if it has any, follow it across and stay under it. The editor says so before the move is saved. A move is sent to the server on the next sync, so a task moved while offline shows in its new list on the device until then.
