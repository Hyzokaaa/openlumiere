// SPDX-FileCopyrightText: 2026 The OpenLumiere Authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app_version.h"
#include "i_release_feed.h"

#include <QTest>

using namespace ol;

class TestAppVersion : public QObject
{
    Q_OBJECT

    static AppVersion v(const char *text) { return *AppVersion::parse(QString::fromLatin1(text)); }

private Q_SLOTS:
    void parses()
    {
        const auto a = AppVersion::parse(u"v0.1.0-beta.2");
        QVERIFY(a);
        QCOMPARE(a->major, 0);
        QCOMPARE(a->minor, 1);
        QCOMPARE(a->patch, 0);
        QCOMPARE(a->prerelease, (QStringList{QStringLiteral("beta"), QStringLiteral("2")}));
        QCOMPARE(a->toString(), QStringLiteral("0.1.0-beta.2"));
        QCOMPARE(v("1.2.3+build.7").toString(), QStringLiteral("1.2.3"));
        QCOMPARE(v("0.1.0-beta.3+dev.40").dev, 40);
        QCOMPARE(v("0.1.0-beta.3+dev.40").toString(), QStringLiteral("0.1.0-beta.3+dev.40"));
        QVERIFY(v("0.1.0-beta.3+dev.40").isDev());
        QVERIFY(!v("1.2.3+dev.0").isDev()); // not a build number: plain metadata
    }

    void rejectsWhatIsNotAVersion_data()
    {
        QTest::addColumn<QString>("text");
        for (const char *t : {"", "1.2", "1.2.3.4", "01.2.3", "1.2.3-", "1.2.3-beta..1", "1.2.3-beta.01", "latest", "v"})
            QTest::newRow(t) << QString::fromLatin1(t);
    }
    void rejectsWhatIsNotAVersion()
    {
        QFETCH(QString, text);
        QVERIFY(!AppVersion::parse(text));
    }

    void ordersLikeSemanticVersioning()
    {
        const QList<AppVersion> ascending{v("0.1.0-alpha"), v("0.1.0-beta"), v("0.1.0-beta.2"), v("0.1.0-beta.10"),
                                          v("0.1.0-beta.10.1"), v("0.1.0-beta.10.1+dev.9"),
                                          v("0.1.0-beta.10.1+dev.10"), v("0.1.0-rc.1"), v("0.1.0"),
                                          v("0.1.0+dev.3"), v("0.1.1"),
                                          v("0.2.0"), v("1.0.0")};
        for (qsizetype i = 1; i < ascending.size(); ++i) {
            QVERIFY2(ascending[i - 1] < ascending[i], qPrintable(ascending[i - 1].toString() + " < " + ascending[i].toString()));
            QVERIFY(ascending[i] > ascending[i - 1]);
        }
        QVERIFY(v("v1.0.0") == v("1.0.0"));
        QVERIFY(v("1.0.0+build.7") == v("1.0.0"));
    }

    void readsGitHubReleases()
    {
        const QByteArray json =
            "[{\"tag_name\": \"v0.1.0-beta.2\","
            "  \"html_url\": \"https://github.com/Hyzokaaa/openlumiere/releases/tag/v0.1.0-beta.2\","
            "  \"name\": \"OpenLumière 0.1.0-beta.2\","
            "  \"prerelease\": true, \"draft\": false, \"assets\": ["
            "    {\"name\": \"SHA256SUMS\", \"browser_download_url\": \"https://github.com/d/SHA256SUMS\"},"
            "    {\"name\": \"\", \"browser_download_url\": \"https://github.com/d/x\"}]},"
            " {\"tag_name\": \"\", \"html_url\": \"x\"},"
            " {\"tag_name\": \"v0.0.9\", \"html_url\": \"https://github.com/Hyzokaaa/openlumiere/releases/tag/v0.0.9\"}]";
        const auto releases = parseGitHubReleases(json);
        QVERIFY(releases);
        QCOMPARE(releases->size(), 2);
        QCOMPARE(releases->at(0).tag, QStringLiteral("v0.1.0-beta.2"));
        QCOMPARE(releases->at(0).name, QStringLiteral("OpenLumière 0.1.0-beta.2"));
        QVERIFY(releases->at(0).prerelease);
        QVERIFY(!releases->at(1).prerelease);
        QCOMPARE(releases->at(0).assets,
                 (QList<ReleaseAsset>{{QStringLiteral("SHA256SUMS"), QStringLiteral("https://github.com/d/SHA256SUMS")}}));
        QVERIFY(!parseGitHubReleases("{\"message\": \"rate limited\"}"));
        QVERIFY(!parseGitHubReleases("<html>"));
    }

    void readsGitHubReleasesFeed()
    {
        // Fallback when the API refuses: the public feed, files by their names.
        const QByteArray xml =
            "<?xml version='1.0' encoding='UTF-8'?>\n"
            "<feed xmlns='http://www.w3.org/2005/Atom' xml:lang='en-US'>\n"
            "  <id>tag:github.com,2008:https://github.com/Hyzokaaa/openlumiere/releases</id>\n"
            "  <link type='text/html' rel='alternate' href='https://github.com/Hyzokaaa/openlumiere/releases'/>\n"
            "  <title>Release notes from openlumiere</title>\n"
            "  <entry>\n"
            "    <id>tag:github.com,2008:Repository/1/v0.1.0-beta.6</id>\n"
            "    <link rel='alternate' type='text/html' href='https://github.com/Hyzokaaa/openlumiere/releases/tag/v0.1.0-beta.6'/>\n"
            "    <title>OpenLumière 0.1.0-beta.6</title>\n"
            "    <content type='html'>&lt;h3&gt;English&lt;/h3&gt;</content>\n"
            "  </entry>\n"
            "  <entry>\n"
            "    <link rel='alternate' type='text/html' href='https://github.com/Hyzokaaa/openlumiere/releases/tag/experimental'/>\n"
            "    <title>OpenLumière 0.1.0-beta.6+dev.120</title>\n"
            "  </entry>\n"
            "  <entry>\n"
            "    <link rel='alternate' type='text/html' href='https://github.com/Hyzokaaa/openlumiere/releases/tag/v1.0.0'/>\n"
            "    <title>OpenLumière 1.0.0</title>\n"
            "  </entry>\n"
            "  <entry>\n"
            "    <link rel='alternate' type='text/html' href='https://evil.example/releases/tag/v9.0.0'/>\n"
            "    <title>OpenLumière 9.0.0</title>\n"
            "  </entry>\n"
            "</feed>\n";
        const auto releases = parseGitHubReleasesAtom(xml);
        QVERIFY(releases);
        QCOMPARE(releases->size(), 3); // not the foreign page
        const ReleaseInfo &beta = releases->at(0);
        QCOMPARE(beta.tag, QStringLiteral("v0.1.0-beta.6"));
        QCOMPARE(beta.name, QStringLiteral("OpenLumière 0.1.0-beta.6"));
        QCOMPARE(beta.pageUrl, QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/tag/v0.1.0-beta.6"));
        QVERIFY(beta.prerelease);
        QVERIFY(beta.assets.contains(ReleaseAsset{
            QStringLiteral("OpenLumiere-0.1.0-beta.6-windows-x64-setup.exe"),
            QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/v0.1.0-beta.6/OpenLumiere-0.1.0-beta.6-windows-x64-setup.exe")}));
        QVERIFY(beta.assets.contains(ReleaseAsset{
            QStringLiteral("SHA256SUMS"),
            QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/v0.1.0-beta.6/SHA256SUMS")}));
        // The experimental build: its version in the title, files without it.
        QCOMPARE(releases->at(1).tag, QStringLiteral("experimental"));
        QCOMPARE(releases->at(1).name, QStringLiteral("OpenLumière 0.1.0-beta.6+dev.120"));
        QVERIFY(releases->at(1).prerelease);
        QVERIFY(releases->at(1).assets.contains(ReleaseAsset{
            QStringLiteral("OpenLumiere-windows-x64.zip"),
            QStringLiteral("https://github.com/Hyzokaaa/openlumiere/releases/download/experimental/OpenLumiere-windows-x64.zip")}));
        QVERIFY(!releases->at(2).prerelease);

        QVERIFY(!parseGitHubReleasesAtom("<html><body>rate limited</body></html>"));
        QVERIFY(!parseGitHubReleasesAtom("not xml"));
    }

    void readsChecksumLists()
    {
        const QByteArray sums =
            "2c26b46b68ffc68ff99b453c1d30413413422d706483bfa0f98a5e886266e7ae  OpenLumiere-1.0.0-windows-x64-setup.exe\n"
            "FCDE2B2EDBA56BF408601FB721FE9B5C338D10EE429EA04FAE5511B68FBF8FB9 *OpenLumiere-1.0.0-windows-x64.zip\n"
            "short  broken.txt\n";
        QCOMPARE(checksumFor(sums, QStringLiteral("OpenLumiere-1.0.0-windows-x64-setup.exe")).value(),
                 QByteArray("2c26b46b68ffc68ff99b453c1d30413413422d706483bfa0f98a5e886266e7ae"));
        // Binary mode and upper case are read too.
        QCOMPARE(checksumFor(sums, QStringLiteral("OpenLumiere-1.0.0-windows-x64.zip")).value(),
                 QByteArray("fcde2b2edba56bf408601fb721fe9b5c338d10ee429ea04fae5511b68fbf8fb9"));
        QVERIFY(!checksumFor(sums, QStringLiteral("broken.txt")));
        QVERIFY(!checksumFor(sums, QStringLiteral("missing.exe")));
    }
};

QTEST_GUILESS_MAIN(TestAppVersion)
#include "tst_app_version.moc"
