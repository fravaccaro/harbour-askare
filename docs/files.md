---
layout: default
title: Sync, files and permissions
parent: Using Askare
nav_order: 5
---

# Sync, files and permissions

## Syncing

A sync reads every task list of the server, merges what it finds into the copy on the device, and uploads whatever was changed here. **Sync** sits in the pulley menu of the task list and of the Lists page, and on the cover.

Three settings decide when a sync happens on its own:

| Setting | Default | What it does |
|---|---|---|
| Sync when the app starts | On | One sync as Askare opens |
| Automatic sync | Off | Every 5, 15, 30 or 60 minutes, only while Askare is running |
| Sync after saving a task | On | Fetches the server's changes once a saved task has been uploaded |

Changes made on the device are kept and uploaded on the next sync, so tasks can be written while the server is out of reach. A task the server keeps rejecting stays marked as changed and is offered again on each run; the reason the server gave is shown above the task list and on the settings page.

### A task changed on both sides

A sync reads the server's version before it uploads anything, so a task changed here and on the server at once is caught before either version is overwritten. The task is held back from the upload, and a row above the task list says how many are waiting. Tapping it opens a page naming the fields the two versions disagree on and what each side says of them, with two answers in the pulley menu:

* **Keep my version** uploads the change made here, over the version the server holds.
* **Keep the server's version** takes what the server holds and drops the change made here.

A task changed to the same effect on both sides is settled without asking. The questions are not written down anywhere: Askare closed before they are answered meets the same tasks again on the next sync.

A task you have open in the editor is no different: the version is the one it had when you opened it, and the edit is made over the task as you opened it, so a sync that brings a newer task while the dialog is up neither lends your older text the newer version nor folds the newer version into it. Accepting the dialog then asks the same question as any other refusal, with the two versions you would expect to choose between, rather than writing over what the server has since been given.

### A task moved on the server

Moving a task to another list is a delete and a create on the server, so a task moved from the web page or from another device looks at first like one that was deleted. It is not: Askare knows it by its uid, so a task you had open in the editor is written into the task where it now lives, in its new list, rather than put back into the old one as a second copy. A move that also changed the task is the ordinary question - both versions to choose from - and the list you did not touch stays untouched. A task whose page is simply open follows it, too: the next refresh finds it gone from the old list, and the page moves to the list it is in now.

### A task deleted on the server

A task can be deleted elsewhere - on the web page, or on another device - while a change to it is still waiting here. The server refuses the upload for naming a version it no longer has, and the sync that follows is what finds the task gone rather than merely changed. The change was yours and nobody has seen it, so the task is written back as it stood here, keeping the subtasks that name it, and Askare says so: *… was deleted on the server. The change made here is kept and sent again.* A task held open in the editor comes back the same way, in the list you saved it into, rather than arriving as a second task of its own. If the deletion was the point and the task is not wanted back, deleting it again is all it takes. A task that was already waiting to be deleted here asks for nothing: the server has done what the delete wanted.

### A task created whose answer never came

A task made while the answer was lost - the connection dropped after the server had already written it - is not made twice: a second attempt at the same address is refused, and the refresh that follows settles the two without a second copy.

Deleting such a task before the server has answered asks the server to delete it rather than assuming it was never there. That is one request more for a task that was never sent at all, and it is what keeps a task you deleted from coming back on the next refresh.

## When the phone cannot keep a task

The tasks live in a file on the phone, and a phone with no room left - or a file that cannot be written any more - is the one thing that can stand between an edit and being kept. Askare says so rather than pretending: *Couldn't save changes on this device. Storage may be full.*

A tick, a completed repeat or a delete that could not be kept stays as it was, and nothing is offered to the server that the phone did not keep. A task the editor could not keep is not lost with the dialog either: the editor opens again with the text still in it, so **Save** can be tried once there is room. Nothing already written is touched by the write that failed, and the task keeps the version it had - a task the server has taken is settled in one write, so a version that landed without its text cannot leave an edit nobody has seen.

A refresh that cannot be written is left for the next one and says nothing: the copy on the phone is the one it was before, and a full device would otherwise raise a message on every refresh. Signing out is the one case that is said plainly, because the copy is meant to be gone: *The tasks on this device could not be removed.*

## Where the data lives

Sailjail, the Sailfish OS sandbox, gives the app three private directories named after the organisation and application of its desktop file:

* `~/.config/org.frapps/harbour-askare` - `settings.conf`, holding the server address, the user name, and the preferences above
* `~/.local/share/org.frapps/harbour-askare` - `askare.db`, the copy of the lists and tasks
* `~/.cache/org.frapps/harbour-askare` - whatever the web view leaves behind while signing in; Askare writes nothing of its own there

The copy of the lists belongs to one account - the server and the user the app password was created for - and the file records which one. A sign-in that names another account empties it rather than reading it, so nothing of one account is shown to another or uploaded to its server; signing in again as the same account keeps it, unsent changes and all. A file written by a version of Askare from before this was recorded keeps its tasks for the account that opens it, which is the one that wrote them.

The app password is not in any of them; it lives in Sailfish Secrets. Signing out empties the copy of the lists and removes the password, and what the server has not been given goes with it - which is why the settings page counts that first.

## Permissions

| Permission | Why |
|---|---|
| `Internet` | Talking to the Nextcloud server over CalDAV |
| `Secrets` | The app password in Sailfish Secrets |
| `WebView` | Signing in through the server's own page |

Askare reads no documents, pictures or memory cards, and does not open the calendar of the device.

## Backup

The settings and the local copy of the tasks are declared for the Sailfish OS backup through `X-HarbourBackup`. The app password lives in Sailfish Secrets and is not part of a backup; sign in again after a restore.
