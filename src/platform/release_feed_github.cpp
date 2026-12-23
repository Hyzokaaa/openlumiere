// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "release_feed.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPromise>
#include <QUrl>

namespace ol {

namespace {

const QUrl kReleasesUrl(QStringLiteral("https://api.github.com/repos/Hyzokaaa/openlumiere/releases?per_page=30"));
// When the API refuses (60 requests an hour per address without an account,
// and many people may share one address), the public feed of the same list.
const QUrl kFeedUrl(QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases.atom"));
constexpr int kTimeoutMs = 20000;
// The answer is a few hundred kB at most; anything bigger is not it.
constexpr qint64 kMaxBytes = 4 * 1024 * 1024;

using Parser = Result<QList<ReleaseInfo>> (*)(const QByteArray &);

class GitHubReleaseFeed final : public IReleaseFeed
{
public:
    QFuture<Result<QList<ReleaseInfo>>> fetch() override
    {
        auto promise = std::make_shared<QPromise<Result<QList<ReleaseInfo>>>>();
        promise->start();
        get(kReleasesUrl, "application/vnd.github+json", parseGitHubReleases,
            [this, promise](Result<QList<ReleaseInfo>> api) {
                if (api) {
                    promise->addResult(std::move(api));
                    promise->finish();
                    return;
                }
                const QString why = api.error().message;
                get(kFeedUrl, "application/atom+xml", parseGitHubReleasesAtom,
                    [promise, why](Result<QList<ReleaseInfo>> feed) {
                        if (!feed)
                            feed = fail(feed.error().code,
                                        QStringLiteral("%1; the public list: %2").arg(why, feed.error().message));
                        promise->addResult(std::move(feed));
                        promise->finish();
                    });
            });
        return promise->future();
    }

private:
    template<typename Done>
    void get(const QUrl &url, const char *accept, Parser parse, Done done)
    {
        QNetworkRequest request(url);
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("OpenLumiere/%1").arg(QCoreApplication::applicationVersion()));
        request.setRawHeader("Accept", accept);
        request.setTransferTimeout(kTimeoutMs);
        // Never leaves HTTPS (QNetworkRequest's default policy already
        // refuses https → http redirects).
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply *reply = m_network.get(request);
        QObject::connect(reply, &QNetworkReply::finished, reply, [reply, parse, done] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError)
                done(fail(Error::Code::Unknown, reply->errorString()));
            else if (reply->bytesAvailable() > kMaxBytes)
                done(fail(Error::Code::InvalidArgument, QStringLiteral("release list too large")));
            else
                done(parse(reply->readAll()));
        });
    }

    QNetworkAccessManager m_network;
};

} // namespace

std::unique_ptr<IReleaseFeed> createReleaseFeed()
{
    return std::make_unique<GitHubReleaseFeed>();
}

} // namespace ol
