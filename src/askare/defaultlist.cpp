#include "defaultlist.h"

#include "url.h"

namespace DefaultList {

bool namesCalendar(const QString &view)
{
    if (view.isEmpty() || view.startsWith(QLatin1String("smart:")))
        return false;

    return view != QLatin1String("current") && view != QLatin1String("today")
            && view != QLatin1String("important") && view != QLatin1String("completed");
}

bool listsCalendar(const QVector<CalendarInfo> &calendars, const QString &href)
{
    const QString wanted = Url::pathWithSlash(href);
    for (const CalendarInfo &info : calendars) {
        if (Url::pathWithSlash(info.href) == wanted)
            return true;
    }
    return false;
}

}
