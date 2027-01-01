#include "ui/dialogasker.h"

#include <QApplication>
#include <QCheckBox>
#include <QMessageBox>
#include <QPushButton>
#include <QTest>
#include <QTimer>

using namespace Qt::StringLiterals;

class TestDialogAsker : public QObject
{
    Q_OBJECT

private slots:
    void yesNo_data();
    void yesNo();
    void customAccept_data();
    void customAccept();
    void checkBoxGatesAccept();
    void withoutParent();

private:
    // Runs check on the open box, then asks
    static int ask(const Question &question, std::function<void(QMessageBox *)> check);
};

int TestDialogAsker::ask(const Question &question, std::function<void(QMessageBox *)> check)
{
    QWidget parent;
    DialogAsker asker(&parent);
    QTimer::singleShot(0, [check] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        check(box);
        // Never leave a failed check hanging
        if (box->isVisible())
            box->reject();
    });
    int calls = 0;
    int result = -1;
    asker.ask(question, [&](bool yes) {
        ++calls;
        result = yes ? 1 : 0;
    });
    // Exactly one answer
    return calls == 1 ? result : -1;
}

void TestDialogAsker::yesNo_data()
{
    QTest::addColumn<int>("button");
    QTest::addColumn<int>("expected");
    QTest::newRow("yes") << int(QMessageBox::Yes) << 1;
    QTest::newRow("no") << int(QMessageBox::No) << 0;
    QTest::newRow("closed") << int(QMessageBox::NoButton) << 0;
}

void TestDialogAsker::yesNo()
{
    QFETCH(int, button);
    QFETCH(int, expected);
    const Question q{u"magic-cuid"_s, Question::Kind::Warning, u"Title"_s, u"Text"_s, {}, {}};
    const int got = ask(q, [button](QMessageBox *box) {
#ifdef Q_OS_MACOS
        QCOMPARE(box->windowTitle(), QString()); // none there
#else
        QCOMPARE(box->windowTitle(), u"Title"_s);
#endif
        QCOMPARE(box->text(), u"Text"_s);
        QCOMPARE(box->icon(), QMessageBox::Warning);
        QCOMPARE(box->standardButtons(), QMessageBox::Yes | QMessageBox::No);
        QCOMPARE(box->defaultButton(), box->button(QMessageBox::No));
        if (button == QMessageBox::NoButton)
            box->reject();
        else
            box->button(QMessageBox::StandardButton(button))->click();
    });
    QCOMPARE(got, expected);
}

void TestDialogAsker::customAccept_data()
{
    QTest::addColumn<bool>("accept");
    QTest::addColumn<int>("expected");
    QTest::newRow("accept") << true << 1;
    QTest::newRow("cancel") << false << 0;
}

void TestDialogAsker::customAccept()
{
    QFETCH(bool, accept);
    QFETCH(int, expected);
    const Question q{u"reset"_s, Question::Kind::Question, u"Reset tag"_s, u"Reset?"_s,
                     u"Reset"_s, {}};
    const int got = ask(q, [accept](QMessageBox *box) {
        QCOMPARE(box->icon(), QMessageBox::Question);
        QCOMPARE(box->defaultButton(), box->button(QMessageBox::Cancel));
        QVERIFY(!box->checkBox());
        QAbstractButton *hit = nullptr;
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == u"Reset"_s)
                hit = b;
        }
        QVERIFY(hit && hit->isEnabled());
        (accept ? hit : box->button(QMessageBox::Cancel))->click();
    });
    QCOMPARE(got, expected);
}

void TestDialogAsker::checkBoxGatesAccept()
{
    const Question q{u"reset-unrecoverable"_s, Question::Kind::Warning, u"Reset tag"_s,
                     u"Reset?"_s, u"Reset"_s, u"I know"_s};
    auto findReset = [](QMessageBox *box) -> QAbstractButton * {
        for (QAbstractButton *b : box->buttons()) {
            if (b->text() == u"Reset"_s)
                return b;
        }
        return nullptr;
    };
    // Unticked: accept disabled, only cancel works
    int got = ask(q, [findReset](QMessageBox *box) {
        QVERIFY(box->checkBox());
        QCOMPARE(box->checkBox()->text(), u"I know"_s);
        QAbstractButton *reset = findReset(box);
        QVERIFY(reset && !reset->isEnabled());
        reset->click();
        QVERIFY(box->isVisible());
        box->button(QMessageBox::Cancel)->click();
    });
    QCOMPARE(got, 0);
    // Ticked: accept works
    got = ask(q, [findReset](QMessageBox *box) {
        box->checkBox()->setChecked(true);
        QAbstractButton *reset = findReset(box);
        QVERIFY(reset && reset->isEnabled());
        reset->click();
    });
    QCOMPARE(got, 1);
}

void TestDialogAsker::withoutParent()
{
    DialogAsker asker(nullptr);
    QTimer::singleShot(0, [] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        QVERIFY(box);
        box->button(QMessageBox::Yes)->click();
    });
    bool answer = false;
    asker.ask({u"x"_s, Question::Kind::Question, {}, {}, {}, {}}, [&](bool yes) { answer = yes; });
    QVERIFY(answer);
}

QTEST_MAIN(TestDialogAsker)
#include "tst_dialogasker.moc"
