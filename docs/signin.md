---
layout: default
title: Signing in
parent: Using Askare
nav_order: 1
---

# Signing in

Enter the address of your Nextcloud server, for example `https://cloud.example.org`, and tap **Sign in**. When the server lives under a path, include that path, as in `https://example.org/nextcloud`. The sign-in page of the server then opens inside Askare: sign in there as you would in a browser. Single sign-on and two-factor authentication work, because whatever the page accepts is what grants access.

Once the server grants access it creates an app password named Askare, and Askare keeps that. Your own password is never asked for and never stored. The app password can be revoked at any time on the server, under *Settings → Security*; Askare then asks to sign in again.

The app password is kept in **Sailfish Secrets**, in a collection locked with the device lock, not in a plain file.

The **Connection** section of the settings page names the server and, under it, the account the app password belongs to, so a server holding more than one account says which one is in use.

## Self-signed certificates

A server whose certificate the device does not trust cannot be reached until **Ignore certificate errors** is turned on. The switch sits on the sign-in page and, afterwards, on the settings page. Leave it off for a server with a certificate the device already trusts.

## When the password cannot be read

Askare waits for Sailfish Secrets before it shows anything. If the secure storage cannot be read - usually because the device lock has not been entered since the phone started - the app says so and offers **Try again** instead of the task list.

The copy of the lists on the phone belongs to the account that wrote it, and the app remembers which one. Signing in again as the same account - the same server and the same user name - finds everything as it was, unsent changes included, and sends them. Signing in as a different account starts from that account's own lists: what the first account had not uploaded is removed with it rather than shown to the second or uploaded to its server, and the app says how much went. Signing out is still the one way to empty the copy on purpose.

## Signing out

**Sign out**, on the settings page, removes the app password from Sailfish Secrets and empties the local copy of the lists and tasks. The app password itself remains listed on the server until you revoke it there.

What has not reached the server goes with it, so signing out with something waiting is never done on a single tap. Where changes are still owed, or a task is waiting for you to choose between its two versions, the button opens a page that says how many of each are waiting and offers the two ways out:

* **Sync and sign out**, in the menu, sends what is waiting first and leaves only once the server has taken all of it. A change the server refuses, or a server that cannot be reached, keeps the tasks on the phone and says so, so nothing leaves half-sent.
* **Sign out anyway** lets it go without sending it. The page has said what that costs.

Navigating back is the third answer: nothing happens and nothing is lost. With nothing waiting, the button keeps its old behaviour and asks once, with a moment to take the tap back.
