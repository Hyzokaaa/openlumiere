// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

// A tiny stand-in for the SubHunter engine (same protocol, see its
// PROTOCOL.md) for OpenLumière's tests: no Python, no network.
// FAKE_ENGINE_MODE:
//   normal           two providers, three results, downloads write a file
//   crash-on-search  exits with code 3 on search.start
//   silent-ping      stops answering after initialize (heartbeat test)
//   no-sync          capabilities.sync = false
//   crash-on-sync    accepts sync.start, then exits with code 3
//   crash-mid-search accepts search.start, then exits with code 3

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void send(const QJsonObject &msg)
{
    QJsonObject m = msg;
    m.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    const QByteArray line = QJsonDocument(m).toJson(QJsonDocument::Compact) + '\n';
    std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
    std::fflush(stdout);
}

void reply(const QJsonValue &id, const QJsonValue &result)
{
    send({{QStringLiteral("id"), id}, {QStringLiteral("result"), result}});
}

void error(const QJsonValue &id, int code, const QString &message)
{
    send({{QStringLiteral("id"), id},
          {QStringLiteral("error"), QJsonObject{{QStringLiteral("code"), code}, {QStringLiteral("message"), message}}}});
}

void notify(const QString &method, const QJsonObject &params)
{
    send({{QStringLiteral("method"), method}, {QStringLiteral("params"), params}});
}

QJsonObject result(const QString &id, const QString &provider, int score)
{
    return {{QStringLiteral("id"), id},           {QStringLiteral("provider"), provider},
            {QStringLiteral("score"), score},     {QStringLiteral("name"), QStringLiteral("Fake.%1").arg(id)},
            {QStringLiteral("language"), QStringLiteral("spa")},
            {QStringLiteral("matchedBy"), score == 100 ? QStringLiteral("hash") : QStringLiteral("release")},
            {QStringLiteral("hearingImpaired"), false}, {QStringLiteral("format"), QStringLiteral("srt")}};
}

} // namespace

int main()
{
    const QByteArray mode = qgetenv("FAKE_ENGINE_MODE");
    bool initialized = false;
    int searches = 0;
    int syncs = 0;
    std::string raw;
    while (std::getline(std::cin, raw)) {
        const QJsonObject msg = QJsonDocument::fromJson(QByteArray::fromStdString(raw)).object();
        const QString method = msg.value(QStringLiteral("method")).toString();
        const QJsonValue id = msg.value(QStringLiteral("id"));
        const QJsonObject params = msg.value(QStringLiteral("params")).toObject();

        if (initialized && mode == "silent-ping")
            continue;
        if (method == QLatin1String("initialize")) {
            if (params.value(QStringLiteral("protocolVersion")).toInt() != 1) {
                error(id, -32003, QStringLiteral("unsupported"));
                continue;
            }
            initialized = true;
            reply(id, QJsonObject{{QStringLiteral("protocolVersion"), 1},
                                  {QStringLiteral("engineVersion"), QStringLiteral("fake")},
                                  {QStringLiteral("capabilities"),
                                   QJsonObject{{QStringLiteral("sync"), mode != "no-sync"},
                                               {QStringLiteral("audioSync"), false}}}});
        } else if (method == QLatin1String("ping")) {
            reply(id, QJsonObject{});
        } else if (method == QLatin1String("search.start")) {
            if (mode == "crash-on-search")
                return 3;
            const QString sid = QStringLiteral("s%1").arg(++searches);
            reply(id, QJsonObject{{QStringLiteral("searchId"), sid}});
            if (mode == "crash-mid-search")
                return 3;
            const auto status = [&](const char *provider, const char *state, int count = -1) {
                QJsonObject p{{QStringLiteral("searchId"), sid}, {QStringLiteral("provider"), QLatin1String(provider)},
                              {QStringLiteral("state"), QLatin1String(state)}};
                if (count >= 0)
                    p.insert(QStringLiteral("count"), count);
                if (QByteArray(state) == "failed")
                    p.insert(QStringLiteral("error"), QStringLiteral("fake outage"));
                notify(QStringLiteral("search.providerStatus"), p);
            };
            status("alpha", "searching");
            status("beta", "searching");
            notify(QStringLiteral("search.result"),
                   {{QStringLiteral("searchId"), sid},
                    {QStringLiteral("results"), QJsonArray{result(sid + QStringLiteral(":1"), QStringLiteral("alpha"), 100),
                                                           result(sid + QStringLiteral(":2"), QStringLiteral("alpha"), 70)}}});
            status("alpha", "done", 2);
            status("beta", "failed");
            notify(QStringLiteral("search.done"), {{QStringLiteral("searchId"), sid},
                                                   {QStringLiteral("total"), 2},
                                                   {QStringLiteral("cancelled"), false}});
        } else if (method == QLatin1String("download")) {
            const QString resultId = params.value(QStringLiteral("resultId")).toString();
            if (!resultId.endsWith(QLatin1String(":1")) && !resultId.endsWith(QLatin1String(":2"))) {
                error(id, -32004, QStringLiteral("unknown result"));
                continue;
            }
            const QString dir = params.value(QStringLiteral("directory")).toString();
            QDir().mkpath(dir);
            const QString path = QDir(dir).filePath(QStringLiteral("fake.spa.srt"));
            QFile f(path);
            f.open(QIODevice::WriteOnly);
            f.write("1\n00:00:01,000 --> 00:00:02,000\nHola\n");
            reply(id, QJsonObject{{QStringLiteral("path"), path},
                                  {QStringLiteral("format"), QStringLiteral("srt")},
                                  {QStringLiteral("language"), QStringLiteral("spa")}});
        } else if (method == QLatin1String("sync.start")) {
            const QString yid = QStringLiteral("y%1").arg(++syncs);
            reply(id, QJsonObject{{QStringLiteral("syncId"), yid}});
            if (mode == "crash-on-sync")
                return 3;
            notify(QStringLiteral("sync.done"), {{QStringLiteral("syncId"), yid},
                                                 {QStringLiteral("result"), QStringLiteral("synced")},
                                                 {QStringLiteral("path"), params.value(QStringLiteral("outputPath"))}});
        } else if (method == QLatin1String("cancel")) {
            reply(id, QJsonObject{});
        } else if (method == QLatin1String("shutdown")) {
            reply(id, QJsonObject{});
            return 0;
        } else if (!id.isUndefined()) {
            error(id, -32601, QStringLiteral("unknown method"));
        }
    }
    return 0;
}
