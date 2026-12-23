// 统计只读取记录，不重新运行银行。按日期和业务类型分组，把每个人从到达到离开的分钟数累加。

#include "daily_statistics.hpp"

namespace a3 {

bool isValidServiceDuration(ServiceType type, int minutes) {
    if (type == ServiceType::General) {
        return minutes >= 1 && minutes <= 5;
    }
    return minutes >= 1 && minutes <= 15;
}

// 先辨别时间有没有值，再检查到达、开始、结束的先后顺序。办理时长应等于结束减开始。
bool validateCompletedRecord(const ServiceRecord& record, std::string& errorMessage) {
    errorMessage.clear();

    if (record.businessDate.empty()) {
        errorMessage = "营业日不能为空";
        return false;
    }
    if (record.ticketNumber <= 0) {
        errorMessage = "取号编号必须大于 0";
        return false;
    }
    if (record.name.empty()) {
        errorMessage = "客户姓名不能为空";
        return false;
    }
    if (record.arrivalMinute < 0 || record.arrivalMinute >= 720) {
        errorMessage = "到达时间必须在 0 至 719 分钟之间";
        return false;
    }
    if (!record.startMinute.has_value() || !record.endMinute.has_value() ||
        !record.serviceMinutes.has_value()) {
        errorMessage = "开始时间、结束时间和办理时长必须完整";
        return false;
    }

    // 确认三个 optional 都有值后，才能用 * 取出里面的整数
    const int start = *record.startMinute;
    const int end = *record.endMinute;
    const int duration = *record.serviceMinutes;

    if (start < record.arrivalMinute) {
        errorMessage = "开始办理时间不能早于到达时间";
        return false;
    }
    if (end <= start) {
        errorMessage = "结束办理时间必须晚于开始办理时间";
        return false;
    }
    if (duration != end - start) {
        errorMessage = "办理时长必须等于结束时间减去开始时间";
        return false;
    }
    if (!isValidServiceDuration(record.serviceType, duration)) {
        errorMessage = (record.serviceType == ServiceType::General)
                           ? "一般业务办理时长必须在 1 至 5 分钟之间"
                           : "特殊业务办理时长必须在 1 至 15 分钟之间";
        return false;
    }

    return true;
}

DailyStatistics computeDailyStatistics(const std::vector<ServiceRecord>& records,
                                       const std::string& businessDate) {
    DailyStatistics result;
    result.businessDate = businessDate;

    for (const ServiceRecord& record : records) {
        if (!businessDate.empty() && record.businessDate != businessDate) {
            continue;
        }
        if (!record.endMinute.has_value()) {
            continue; // 未办完的记录不计入统计
        }

        // 005 的 24 减 10 得 14。若改成减开始时间 16，就只剩办理的 8 分钟，漏掉排队。
        // 这里减的是到达时刻。赵明从第 10 分钟等到第 16 分钟，办到第 24 分钟，逗留就是 14 分钟。
        // 根据业务类别拿到对应统计对象的引用，后面加人数和分钟数时改的就是原对象。
        const int stayMinutes = *record.endMinute - record.arrivalMinute;
        // 用引用指向对应分类，避免把更新逻辑写两遍
        CategoryStatistics& target =
            (record.serviceType == ServiceType::Special) ? result.special : result.general;
        target.count += 1;
        target.totalStayMinutes += stayMinutes;
    }

    // 算出平均值：注意必须先转成 double，否则 C++ 整数相除会直接丢掉小数部分
    // 先把每类总时长累加完，只在最后除一次。空分类保持默认值，不做除以零的运算。
    // 一般业务总计 11 分钟，除以 3 会有小数。先转成浮点再除，不能先做整数除法再转换。
    // 如果一人也没有，平均数没有定义。保留空值可以让界面区分无人和平均值为零。
    auto finalize = [](CategoryStatistics& category) {
        if (category.count > 0) {
            category.averageStayMinutes =
                static_cast<double>(category.totalStayMinutes) / category.count;
        }
    };
    finalize(result.general);
    finalize(result.special);

    return result;
}

} // namespace a3
