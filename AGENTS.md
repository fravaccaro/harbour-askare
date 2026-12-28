# Agent Guidelines & Engineering Standards

This document defines architectural boundaries, coding conventions, and workflow rules for AI agents and contributors working on this Qt/QML codebase. All changes must strictly adhere to these guidelines.

---

## 1. Single Responsibility & Function Granularity

Write small, deterministic functions that perform exactly one task.

- **One purpose per unit:** A function must either transform data, query state, or trigger an action—never all three simultaneously.
- **Function size:** Keep C++ functions under 25 lines and QML/JS functions under 15 lines. If a function requires branching across multiple logical stages, decompose it into private helpers.
- **C++ Purity:** Prefer pure free functions (in anonymous namespaces or dedicated utility namespaces) or `const` member methods over state-mutating routines. Avoid hidden side effects.
- **Declarative first in QML:** Do not use JavaScript functions in QML for behavior that can be expressed declaratively with state bindings, `Binding`, or property expressions.

---

## 2. Reuse & Dependency Discipline

Never re-implement existing logic. Search the repository before adding new helpers or algorithms.

- **Check core utilities first:** Review existing utility modules, shared helpers, and base models before writing new logic.
- **Leverage Qt APIs:** Prefer standard Qt primitives (`QStringView`, `QDir`, `QUrl`, `QRegularExpression`, `QtConcurrent`) and standard library algorithms (`<algorithm>`) over custom parsing or filtering loops.
- **DRY enforcement:** If identical logic appears in two places, extract it into a shared utility class/function or a reusable QML component immediately.
- **Minimal coupling:** New helpers must accept the narrowest required type (e.g., pass `QStringView` or `const QUrl&` rather than entire configuration objects).

---

## 3. Code Style & Conventions

Follow official Qt and QML style guides consistently across the entire project.

### C++ Standards
- **Naming:**
  - Classes and Structs: `PascalCase`
  - Functions and Methods: `camelCase`
  - Member variables: `m_camelCase`
  - Constants and Enums: `PascalCase` or `kCamelCase`
- **Modern C++:** Target C++11, matching the Sailfish OS Qt 5.6 toolchain. Prefer `auto` only when the concrete type is explicitly repeated on the right side of the assignment. Do not use `QStringView`.
- **Memory & Object Trees:**
  - Strictly use `QObject` parent-child hierarchy for ownership where applicable.
  - Use smart pointers (`std::unique_ptr`, `QPointer`, `QSharedPointer`) when `QObject` ownership is insufficient. Never leave raw owning pointers.
- **Signals & Slots:** Use the modern compile-time syntax exclusively (`connect(sender, &Sender::signal, receiver, &Receiver::slot)`). String-based `SIGNAL()` and `SLOT()` macros are forbidden.

### QML Standards
- **Property Order:** Maintain uniform declaration order within every QML element:
  1. `id`
  2. Property declarations (`property int count`)
  3. Signal declarations
  4. JavaScript functions
  5. Object properties (`x`, `y`, `width`, `height`)
  6. Visual layout anchors (`anchors.*`)
  7. Appearance properties (`color`, `opacity`, `visible`)
  8. Signal handlers (`onClicked`, `onTextChanged`)
  9. Child items / Components
  10. States and transitions
- **Property Bindings:** Avoid breaking declarative bindings with imperative JavaScript assignments (e.g., avoid `width = parent.width` inside an imperative handler).
- **Handlers:** Avoid inline heavy JavaScript inside event handlers (`onClicked: { ... }`). Delegate non-trivial logic to dedicated C++ backend slots or well-scoped helper functions.

---

## 4. QML Component Library Development & Maintenance

Shared UI elements must live in the designated design system / component library module.

- **Atomic Design:** Keep reusable UI controls (`AppButton`, `AppTextInput`, `AppDialog`) decoupled from application domain state and network models.
- **Strict Encapsulation:**
  - Never reference outer parent IDs or global singleton models directly inside library components.
  - Expose external behavior exclusively via explicit `property`, `signal`, and alias declarations.
- **Documentation:** Every reusable component must contain a brief QDoc/header comment explaining its properties, signals, and an example usage snippet.
- **Preview & Isolation:** Ensure shared components can instantiate independently inside a dummy test harness or `qmlscene` without crashing due to missing backend dependencies.

---

## 5. Living Documentation & Continuous Alignment

This document is a living contract. Keeping it accurate is part of the implementation definition of done.

- **Synchronized updates:** When refactoring directory layouts, changing project dependencies, deprecating utilities, or establishing new UI patterns, update this file in the exact same commit or pull request.
- **Agent Verification Step:** Before concluding any task, verify:
  1. Did I introduce any duplicate logic?
  2. Are all new QML components properly isolated and placed in the component library?
  3. Does the implementation violate any convention stated in this file?

---

## 6. Project layout

| Path | Purpose |
|---|---|
| `src/askare/config.*` | Server URL, user name, TLS preference |
| `src/askare/secretsstore.*` | App password in a device-lock Sailfish Secrets collection |
| `src/askare/loginflow.*` | Nextcloud login flow v2 |
| `src/askare/httpclient.*` | `QNetworkAccessManager` wrapper |
| `src/askare/davclient.*` | CalDAV PROPFIND, REPORT, PUT, DELETE |
| `src/askare/davxml.*` | DAV XML readers |
| `src/askare/ics.*` | VTODO unfold, parse, rewrite, and the occurrence a repeating task stands at |
| `src/askare/recurrence.*` | The RRULE of a repeating task and the days it names |
| `src/askare/sharedtext.*` | Text and addresses shared from other apps, made fit for a task |
| `src/askare/store.*` | SQLite copy of lists and tasks |
| `src/askare/defaultlist.*` | What the view the app opens on names, and whether the server still lists it |
| `src/askare/newtaskdefaults.*` | What a new task is filled in with, from the preferences, the lists and the moment it is made |
| `src/askare/taskedit.*` | What a save composes: the file an edit is written over, the version it offers, and the repeat object the editor shows |
| `src/askare/session.*` | QML-facing controller |
| `src/askare/calendarmodel.*` | Task list model |
| `src/askare/taskmodel.*` | Tasks of one list |
| `src/askare/smartlistmodel.*` | Saved searches, with the count of each |
| `qml/pages/*` | Silica pages |
| `qml/components/*` | Shared QML such as the SupportMe dialog |
| `qml/icons/*` | Custom 112×112 wireframe SVG field and menu icons |
| `qml/modules/Opal/*` | Bundled Opal About, SupportMe, and LinkHandler modules |
| `harbour-askare.desktop.in` | The template the desktop file is generated from, holding its English strings |
| `translations/desktop/*` | The gettext resource of those strings: the `.pot`, a `.po` per language and `LINGUAS` |
| `scripts/*` | Maintenance run by hand, not by the build |
| `tests/*` | QtTest cases for the recurrence engine, the ICS layer, what a new task is filled in with, what a save composes, the account a copy belongs to, the session that binds it and the HTTP client, each directory with its own `.pro` |
| `README.md`, `docs/*` | Documentation site: Jekyll with `just-the-docs`, configured in `_config.yml` |
| `landing/index.html` | Marketing page, kept out of the Jekyll build; published copy lives in the portfolio site |

Networking and ICS stay in C++. Pages bind to `Askare`, `Calendars`, `Tasks`, and `SmartLists`.

A list model is brought to its new contents **in place** - insert, move, remove and `dataChanged`, matched on a stable key - and never through `beginResetModel()`. A reset destroys every delegate, and a delegate is where a Silica remorse lives, so a reload would throw away a delete the user had already begun on another row.

Ordering is part of a saved view: `TaskModel` sorts inside the fixed To do, Completed and Cancelled groups, using a smart list's saved `sort`/`sortOrder` or the global default. A concrete sort counts as a filter; **App default** does not.

The view Askare opens on is a preference of this device: `Config::defaultList()` holds All (empty), a built-in view's name, `smart:<id>`, or a calendar href. `Session::applyDefaultList()` opens it as the app comes up and when it is chosen, and never on a pull, which must leave the view the user is on alone. A saved search is named by the id it was filed under, and one deleted from the Lists page takes its default with it; a task list the server no longer lists, seen as a pull reads the calendars (`DefaultList::listsCalendar()`), takes the view showing it back to All and the default naming it with it, rather than leaving either naming nothing.

What a new task is filled in with is a preference of this device too: `Config` holds the list, the due day, the time and the reminder under `newTask/`, and `NewTaskDefaults::fields()` turns them into the editor's properties. It is asked as the editor opens, never earlier, since "today" and the hours left of it move on while the app runs. Every way to a new task goes through `newTaskProperties()` in `qml/harbour-askare.qml`, where what the entry point brings itself wins; a subtask does not, and takes no defaults. The list is let go of where the default list is: when a pull no longer finds it and when another account signs in.

A repeating task is **one resource**: a master VTODO with its `RRULE`, and, when another client writes one, a component per occurrence that overrides it, marked by `RECURRENCE-ID`. `Ics::rewrite()` takes on the fields of the master alone and leaves an override byte for byte as it arrived, since an override is another client's record of that occurrence. What the views read is the first occurrence still open - `Ics::standing()` - so completing one is `Ics::completion()`: the master moves to the next occurrence, or closes on the last, with `COUNT` stepped down; Askare writes no override, since a `RECURRENCE-ID` before the advanced `DTSTART` is invalid to some clients. `Ics::reopening()` opens a closed series again, and still removes a completed override on the master's own day when a foreign client wrote one. Closing the whole series is `Ics::seriesCompletion()`: the master is completed at the current occurrence and keeps the rule, with no override written. Stored `due` stays the master's, which is the occurrence open today because completion moves it forward. Today is a date rather than a sync, so `Session::applyDayTimer()` reloads the views at local midnight. The editor writes a rule as a plain repeat object through `TaskEdit::compose()`; a rule outside the supported subset, or one the dialog cannot carry whole, is shown as a custom repeat and left untouched.

A write names the version its text was read at, and is composed over the file that text was read from, rather than over the row as a pull has left it. `TaskEditPage` can be held open across a pull, and without the two the older text would carry the newer ETag and take on the newer file's parts - overrides and all - with neither shown to the user. The editor takes `versionOfTask()` and `taskFile()` as it opens and hands both back through `saveTask()`; `TaskEdit::compose()` does the writing, in `taskedit.*` where it is pure and tested, and `TaskEdit::versionToWrite()` the offering. A writer that works from the row as it stands gives neither. A row that has gone altogether gives no version either, and comes back as itself: its uid and its address, so the subtasks naming it follow, rather than as a new task under a new uid. A task another client carried to another list is nearer still: `Store::taskForEdit()` finds the row by the uid the save carries, and the edit is written where the task now lives, since `TaskEdit::movesList()` reads a dialog's own list from its href and a list it was not changed to carries nothing. A pull tells the same story from its side: `mergeRemote()` reports the rows a listing no longer carries, the run keeps them until every calendar has been read, and `followGone()` follows each uid that lives elsewhere now - so a page open on a moved task moves with it rather than sitting on an href that no longer exists.

Every write to the store answers, because a device that will not take one refuses it silently otherwise: a disk with no room left, or `askare.db` gone bad. `Store::inTransaction()` holds together the writes that have to land as one - a settle (`acceptRemote()`), a subtree carried to another list (`carryOver()`), a calendar's pull (`mergeRemote()`) - so a version cannot land without its text, or half a move leave a task in both lists. `Session::saveTask()` answers whether the edit was kept and says so through `notice()`, and the error line stays the sync's own. The editor has already been accepted by then, so `TaskEditPage` hands its fields back and the window opens another editor with them once the stack has settled.

A create is the one write whose answer is worth doubting: the request names a resource the server may already hold, so `Session::pushNext()` stamps the row through `Store::markOffered()` before it goes out, and the mark is kept until `markClean()` settles it. What it decides is a delete: `Store::retire()` removes a row at once only when the server never saw it and it was never offered, and marks the rest, a `DELETE` for an href the server does not hold being answered `404`, which is a success. Without it, a task created, unanswered and then deleted was dropped locally, and the copy the server may have made came back on the next pull.

The database is upgraded in place and then verified: `taskColumnNames()` and `calendarColumnNames()` are both the selects and the `PRAGMA table_info` check, since an `ALTER` that fails because the column is already there cannot say whether one arrived. A file that still lacks a column is refused whole - `open()` closes it and answers false, and `Session` says so at startup - rather than left open with every query failing silently.

Before `logout()` clears anything it lets go of what is still travelling: `DavClient::abandon()` and `HttpClient::abandon()` drop every reply without emitting either signal, and the run's queues, `m_inFlight` and `setBusy(false)` go with them. An answer arriving afterwards would otherwise write about the account just left into a store emptied for the next one, and a run left busy would refuse every later sync. `forgetServerState()` is that letting go, and the one place it is written down: `logout()` calls it before the store is emptied, and `adoptAccount()` calls it before another account is read.

`askare.db` is one account's copy, not "the tasks", and it says whose: `Store::accountKey()` folds the server as `Url::normalizeServer()` does, makes a SHA-256 of it together with the user name, and `bindAccount()` records that mark in the file's `meta` table. A mark naming another account is a copy of the account before, which is dropped in the same write that records the new one - so what one account has not sent is never shown to the account that signs in next, nor offered to its server. `Session::adoptAccount()` is the only place the binding moves: the constructor binds before the store is first read, and `applyCredentials()` binds on every sign-in and every sync, which is what catches a server or user set without one. The same account signing in again - the ordinary revoked password - finds its mark and its owed rows untouched, and the run that follows sends them. A file that carries no mark was written before accounts were told apart: its rows belong to the account that opens it, which claims it, and nothing is dropped then. Dropping is said through `notice()` with what it cost, since losing what was owed is never silent.

Leaving an account is the one act that drops what has not reached the server, and it is never done without saying so. `owedCount` - the rows the server has not been told about, counted in the database by `Store::dirtyCount()` - is how much there is to lose, and `SettingsPage` reads it: nothing waiting signs out through the remorse it always had, while anything waiting opens `SignOutPage`, whose pulley offers **Sync and sign out** (a run of the app's own once any already going out has finished, leaving only when `owedCount` and `conflictCount` are both zero) and **Sign out anyway**, which calls `logout()` because the page has just said what it drops. `logout()` itself keeps no guard: it is the discard, and the page before it is the warning.

The name the sharing list calls the app, `Description` in the `[X-Share Method task]` section, is a string of the desktop file like `Comment`, and is translated there with `Description[<code>]` lines. Neither can come from the `.ts` files: the catalog route of `MDesktopEntry` reads `/usr/share/translations`, where a Harbour package may install nothing. The two of them are a gettext resource of their own instead - `harbour-askare.desktop.in` and `translations/desktop/` - and `harbour-askare.desktop` is **generated from them by `scripts/desktop-translations.sh` and committed**, so that no build needs gettext. Edit the template, never the desktop file.

User documentation lives under `docs/`, developer documentation under `docs/devel/`. A change to behaviour, settings, permissions or the build updates the matching page in the same commit.

Sailjail private directories follow `OrganizationName` / `ApplicationName`:

- `~/.config/org.frapps/harbour-askare`
- `~/.local/share/org.frapps/harbour-askare`
- `~/.cache/org.frapps/harbour-askare`