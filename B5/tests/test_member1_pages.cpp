// 从表格获得输入快照，再检查结果展示。编辑锁定和无效输入都要在界面上验证。

#include "solver/assignment_solver.hpp"
#include "ui/cost_input_page.hpp"
#include "ui/result_page.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QTemporaryDir>

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

void require(bool condition, const char* description) {
    if (!condition) {
        throw std::runtime_error(description);
    }
}

template <typename Widget>
Widget& control(const QWidget& page, const char* name) {
    auto* found = page.findChild<Widget*>(QString::fromLatin1(name));
    require(found != nullptr, name);
    return *found;
}

void writeFile(const QString& path, const QByteArray& content) {
    QFile file(path);
    require(file.open(QIODevice::WriteOnly), "无法创建测试输入文件");
    require(file.write(content) == content.size(), "未完整写入测试输入文件");
}

void checkResult(b5::ResultPage& page, const b5::CostMatrix& matrix) {
    page.setCompletedResult(matrix, b5::solveAssignment(matrix));
    auto& assignments = control<QTableWidget>(page, "assignments");
    require(assignments.rowCount() == 3, "应显示三项任务");
    const QStringList expectedPeople = {
        QStringLiteral("人员 2"), QStringLiteral("人员 1"), QStringLiteral("人员 3"),
    };
    const QStringList expectedCosts = {
        QStringLiteral("6"), QStringLiteral("2"), QStringLiteral("1"),
    };
    for (int row = 0; row < assignments.rowCount(); ++row) {
        const auto* person = assignments.item(row, 1);
        const auto* cost = assignments.item(row, 2);
        require(person && person->text() == expectedPeople.at(row), "人员编号显示错误");
        require(cost && cost->text() == expectedCosts.at(row), "单项费用显示错误");
    }
    require(control<QLabel>(page, "minimumTotalCost").text().endsWith(QStringLiteral("9")),
            "最小总费用应为 9");
    require(control<QPlainTextEdit>(page, "unassignedPeople").toPlainText() ==
                QStringLiteral("人员 4"),
            "应显示人员 4 未分配");
}

void runPageChecks() {
    b5::CostInputPage input;
    b5::ResultPage result;
    QObject::connect(&input, &b5::CostInputPage::matrixChanged, &result, &b5::ResultPage::clear);
    auto& table = control<QTableWidget>(input, "costMatrix");
    auto& people = control<QSpinBox>(input, "personCount");
    auto& tasks = control<QSpinBox>(input, "taskCount");
    auto& total = control<QLabel>(result, "minimumTotalCost");
    QString error;
    require(!input.matrixSnapshot(error), "空费用不能交给求解器");
    require(table.currentRow() == 0 && table.currentColumn() == 0, "空格定位错误");

    const std::vector<int> sampleData = {9, 2, 7, 6, 4, 3, 5, 1, 1, 8, 7, 6};
    for (int row = 0; row < table.rowCount(); ++row) {
        for (int column = 0; column < table.columnCount(); ++column) {
            const auto index = static_cast<std::size_t>(row * table.columnCount() + column);
            table.setItem(row, column, new QTableWidgetItem(QString::number(sampleData.at(index))));
        }
    }
    const auto manual = input.matrixSnapshot(error);
    require(manual && manual->rawData() == sampleData, "手工录入样例失败");
    checkResult(result, *manual);

    table.item(1, 2)->setText(QStringLiteral("2147483648"));
    require(total.text().isEmpty(), "修改矩阵后应清除旧结果");
    require(!input.matrixSnapshot(error), "超范围费用不能交给求解器");
    require(table.currentRow() == 1 && table.currentColumn() == 2, "超范围费用定位错误");
    require(manual->at(1, 2) == 3, "编辑表格不能改变旧矩阵快照");

    input.setSamplePath(QStringLiteral("B5/data/assignment.txt"));
    control<QPushButton>(input, "loadSample").click();
    const auto imported = input.matrixSnapshot(error);
    require(imported && imported->rawData() == manual->rawData(), "导入样例与手工录入不一致");
    checkResult(result, *imported);

    QTemporaryDir temp;
    require(temp.isValid(), "无法创建临时目录");
    const QString unicodePath = temp.filePath(QStringLiteral("费用样例.txt"));
    writeFile(unicodePath, QByteArray("1 1\n7\n"));
    require(input.importFile(unicodePath, error), "应能导入中文路径的文件");
    const auto oneCell = input.matrixSnapshot(error);
    require(oneCell && oneCell->size() == 1 && oneCell->at(0, 0) == 7, "中文路径读入数据错误");
    const QString invalidPath = temp.filePath(QStringLiteral("invalid.txt"));
    writeFile(invalidPath, QByteArray("2 2\n1\n2 3 4\n"));
    require(!input.importFile(invalidPath, error) && error.contains(QStringLiteral("第 1 行")),
            "畸形费用行应报错并指出行号");
    writeFile(invalidPath, QByteArray("10000 10000\n"));
    require(!input.importFile(invalidPath, error) && error.contains(QStringLiteral("100000")),
            "应在读取大矩阵正文前提示编辑上限");
    const auto retained = input.matrixSnapshot(error);
    require(retained && retained->rawData() == oneCell->rawData(), "导入失败应保留原有矩阵");

    tasks.setValue(2);
    require(!input.matrixSnapshot(error), "任务数不能大于人数");
    people.setValue(3);
    require(!input.matrixSnapshot(error) && error.contains(QStringLiteral("应用")),
            "未应用的新尺寸不能提交");
    control<QPushButton>(input, "applyDimensions").click();
    require(table.rowCount() == 3 && table.columnCount() == 2 && table.item(0, 0) &&
                table.item(0, 0)->text() == QStringLiteral("7"),
            "调整尺寸应保留重叠区域的数据");

    auto& generate = control<QPushButton>(input, "generateMatrix");
    control<QSpinBox>(input, "minCost").setValue(10);
    control<QSpinBox>(input, "maxCost").setValue(12);
    control<QSpinBox>(input, "seed").setValue(516);
    generate.click();
    const auto generated = input.matrixSnapshot(error);
    require(generated && generated->rows() == 3 && generated->cols() == 2,
            "随机矩阵应使用指定尺寸");
    generate.click();
    const auto repeated = input.matrixSnapshot(error);
    require(repeated && generated->rawData() == repeated->rawData(), "同一种子应得到同一矩阵");
    for (int cost : generated->rawData()) {
        require(cost >= 10 && cost <= 12, "随机费用应位于闭区间内");
    }
    control<QSpinBox>(input, "maxCost").setValue(9);
    generate.click();
    const auto afterInvalidRange = input.matrixSnapshot(error);
    require(afterInvalidRange && afterInvalidRange->rawData() == generated->rawData(),
            "随机费用范围无效时应保留原矩阵");

    input.setEditingLocked(true);
    require(!table.isEnabled() && !generate.isEnabled(), "求解时应锁定录入操作");
    input.setEditingLocked(false);
    require(table.isEnabled() && generate.isEnabled(), "求解后应恢复录入操作");

    checkResult(result, *imported);
    result.setCancelled();
    require(total.text().isEmpty() && control<QTableWidget>(result, "assignments").rowCount() == 0,
            "取消后不能显示此前的最优费用或方案");
    checkResult(result, *imported);
    result.setError(QStringLiteral("测试错误"));
    require(total.text().isEmpty() &&
                control<QLabel>(result, "resultStatus").text() == QStringLiteral("测试错误"),
            "错误状态应清除旧结果并显示原因");

    const QString screenshotDir = qEnvironmentVariable("B5_MEMBER1_SCREENSHOTS");
    if (!screenshotDir.isEmpty()) {
        control<QSpinBox>(input, "maxCost").setValue(12);
        control<QPushButton>(input, "loadSample").click();
        checkResult(result, *imported);
        input.resize(700, 540);
        result.resize(700, 440);
        const QDir output(screenshotDir);
        require(input.grab().save(output.filePath(QStringLiteral("b5-cost-input.png"))),
                "无法保存录入页截图");
        require(result.grab().save(output.filePath(QStringLiteral("b5-result.png"))),
                "无法保存结果页截图");
    }
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    try {
        runPageChecks();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return EXIT_FAILURE;
    }
    std::cout << "B5 成员 1 页面测试全部通过。\n";
    return EXIT_SUCCESS;
}
