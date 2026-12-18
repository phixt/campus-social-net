#include "social_api.h"

#include <QApplication>
#include <QLabel>
#include <QMainWindow>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    SocialEngine *engine = social_engine_create();
    size_t students = 0;
    size_t edges = 0;
    if (engine) {
        social_engine_stats(engine, &students, &edges);
    }

    QMainWindow window;
    window.setWindowTitle(QStringLiteral("校园社交网络分析与好友推荐系统（骨架验证）"));
    window.resize(960, 640);

    auto *label = new QLabel(
        QStringLiteral("纯 C 核心连接成功（当前学生：%1，关系边：%2）。\n"
                       "待 L1/L2 核心内核就绪后，按 include/social_api.h 接入完整可视化界面。")
            .arg(students)
            .arg(edges),
        &window
    );
    label->setAlignment(Qt::AlignCenter);
    window.setCentralWidget(label);
    window.show();

    int ret = app.exec();
    social_engine_destroy(engine);
    return ret;
}
