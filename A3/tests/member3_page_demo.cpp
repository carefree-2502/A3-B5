// 只打开模拟页，方便单独核对窗口和叫号。这里的显示结果不会替代主窗口的保存流程。

// 成员 3 模拟页独立演示入口：只创建「银行模拟」页面，用来单独展示和手工验收。
// 不参与 a3_bank 主程序链接；正式程序通过 MainWindow::Pages 接入同一个页面。
// 构建（Qt Creator 或命令行，使用 Qt 6.12.1 MinGW kit）：
//   cmake -S A3 -B build\qt -G Ninja -DCMAKE_BUILD_TYPE=Debug
//   cmake --build build\qt --target member3_page_demo
// 运行：
//   .\build\qt\member3_page_demo.exe

#include "../ui/bank_simulation_page.hpp"
#include "../ui/member1_style.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QObject>
#include <QString>

#include <string>
#include <vector>

namespace {

// 第 6 节固定样例：一般 5/2/4 分钟，特殊 15/8 分钟，默认 3 个一般窗口 + 1 个特殊窗口。
std::vector<a3::Customer> sampleCustomers() {
    auto makeCustomer = [](const std::string& name, int arrivalMinute, a3::ServiceType serviceType,
                           int serviceMinutes) {
        a3::Customer customer;
        customer.name = name;
        customer.arrivalMinute = arrivalMinute;
        customer.serviceType = serviceType;
        customer.fixedServiceMinutes = serviceMinutes;
        return customer;
    };

    return {
        makeCustomer("陈晓", 0, a3::ServiceType::General, 5),
        makeCustomer("王宁", 1, a3::ServiceType::Special, 15),
        makeCustomer("李晨", 1, a3::ServiceType::General, 2),
        makeCustomer("周悦", 6, a3::ServiceType::General, 4),
        makeCustomer("赵明", 10, a3::ServiceType::Special, 8),
    };
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("A3BankSimulation"));

    a3::BankSimulationPage page;
    page.setWindowTitle(QStringLiteral("银行模拟页（成员 3 独立演示）"));
    page.setCustomers(sampleCustomers());

    QObject::connect(&page, &a3::BankSimulationPage::saveRequested, &page, [&page]() {
        const a3::SimulationResult& result = page.result();
        int generalCount = 0;
        int specialCount = 0;
        for (const a3::ServiceRecord& record : result.records) {
            if (record.serviceType == a3::ServiceType::Special) {
                ++specialCount;
            } else {
                ++generalCount;
            }
        }
        a3::showMemberMessage(
            &page, QMessageBox::Information, QStringLiteral("模拟结果（演示）"),
            QStringLiteral("营业日：%1\n记录数：%2（一般 %3、特殊 %4）\n\n"
                           "正式程序中这里会交给「记录与统计」页保存；同一天已有记录时先确认是否覆盖。")
                .arg(QString::fromStdString(result.businessDate))
                .arg(static_cast<int>(result.records.size()))
                .arg(generalCount)
                .arg(specialCount));
    });

    page.resize(1080, 860);
    page.show();
    return app.exec();
}
