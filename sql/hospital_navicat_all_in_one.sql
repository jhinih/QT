-- =============================================================
-- Navicat 一键脚本：建库 + 5 张表 + 示例数据（实验步骤 1「设计数据库表」截图用）
--
-- 用法：Navicat → 点选任意一个 MySQL 连接 →「查询」→「新建查询」→
--       把本文件内容粘进去（或「载入」本文件）→ 点「运行」。
--       脚本自己 CREATE DATABASE 并 USE，不需要先手工新建数据库。
--       运行完在左侧连接上右键「刷新」，展开 hospital_clinic 即可看到 5 张表。
-- 可重复运行：CREATE TABLE IF NOT EXISTS + INSERT IGNORE，不会因重复执行报错。
-- 与 sql/hospital_schema.sql、sql/hospital_seed.sql 内容一致，只是合并成一次执行。
-- =============================================================

CREATE DATABASE IF NOT EXISTS `hospital_clinic`
    DEFAULT CHARACTER SET utf8mb4
    DEFAULT COLLATE utf8mb4_unicode_ci;

USE `hospital_clinic`;

-- 1. 用户表（登录账号）
CREATE TABLE IF NOT EXISTS `User` (
    `ID`       VARCHAR(32)  NOT NULL COMMENT '用户编号，主键',
    `FULLNAME` VARCHAR(50)  NOT NULL COMMENT '姓名',
    `USERNAME` VARCHAR(50)  NOT NULL COMMENT '登录用户名',
    `PASSWORD` VARCHAR(64)  NOT NULL COMMENT '登录密码',
    PRIMARY KEY (`ID`),
    UNIQUE KEY `UK_User_USERNAME` (`USERNAME`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='系统用户表';

-- 2. 科室表
CREATE TABLE IF NOT EXISTS `Department` (
    `ID`   VARCHAR(32) NOT NULL COMMENT '科室编号，主键',
    `NAME` VARCHAR(50) NOT NULL COMMENT '科室名称',
    PRIMARY KEY (`ID`),
    UNIQUE KEY `UK_Dept_NAME` (`NAME`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='科室信息表';

-- 3. 医生表（DEPARTMENT_ID 外键关联 Department.ID）
CREATE TABLE IF NOT EXISTS `Doctor` (
    `ID`            VARCHAR(32) NOT NULL COMMENT '医生编号，主键',
    `EMPLOYEENO`    VARCHAR(32) NOT NULL COMMENT '工号',
    `NAME`          VARCHAR(50) NOT NULL COMMENT '姓名',
    `DEPARTMENT_ID` VARCHAR(32) NULL     COMMENT '所属科室编号',
    PRIMARY KEY (`ID`),
    UNIQUE KEY `UK_Doctor_EMPLOYEENO` (`EMPLOYEENO`),
    KEY `IX_Doctor_DEPT` (`DEPARTMENT_ID`),
    CONSTRAINT `FK_Doctor_Dept` FOREIGN KEY (`DEPARTMENT_ID`)
        REFERENCES `Department` (`ID`) ON DELETE SET NULL ON UPDATE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='医生信息表';

-- 4. 患者表
CREATE TABLE IF NOT EXISTS `Patient` (
    `ID`               VARCHAR(32)  NOT NULL COMMENT '患者编号，主键',
    `ID_CARD`          VARCHAR(20)  NULL     COMMENT '身份证号',
    `NAME`             VARCHAR(50)  NOT NULL COMMENT '姓名',
    `SEX`              INTEGER      NULL     COMMENT '性别：0-女，1-男',
    `DOB`              VARCHAR(10)  NULL     COMMENT '出生日期 yyyy-MM-dd',
    `HEIGHT`           REAL         NULL     COMMENT '身高 cm',
    `WEIGHT`           REAL         NULL     COMMENT '体重 kg',
    `MOBILEPHONE`      VARCHAR(20)  NULL     COMMENT '手机号',
    `AGE`              INTEGER      NULL     COMMENT '年龄（由出生日期计算）',
    `CREATEDTIMESTAMP` VARCHAR(20)  NULL     COMMENT '记录创建时间 yyyy-MM-dd HH:mm:ss',
    PRIMARY KEY (`ID`),
    UNIQUE KEY `UK_Patient_IDCARD` (`ID_CARD`),
    KEY `IX_Patient_NAME` (`NAME`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='患者信息表';

-- 5. 用户操作记录表（USER_ID 外键关联 User.ID）
CREATE TABLE IF NOT EXISTS `History` (
    `ID`        VARCHAR(32)  NOT NULL COMMENT '记录编号，主键',
    `USER_ID`   VARCHAR(32)  NULL     COMMENT '操作用户编号',
    `EVENT`     VARCHAR(200) NULL     COMMENT '操作事件描述',
    `TIMESTAMP` VARCHAR(20)  NULL     COMMENT '发生时间 yyyy-MM-dd HH:mm:ss',
    PRIMARY KEY (`ID`),
    KEY `IX_History_USER` (`USER_ID`),
    KEY `IX_History_TIME` (`TIMESTAMP`),
    CONSTRAINT `FK_History_User` FOREIGN KEY (`USER_ID`)
        REFERENCES `User` (`ID`) ON DELETE SET NULL ON UPDATE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='用户操作记录表';

-- ===================== 示例数据 =====================
INSERT IGNORE INTO `User` (`ID`, `FULLNAME`, `USERNAME`, `PASSWORD`) VALUES
 ('U001', '系统管理员', 'admin', '123456');

INSERT IGNORE INTO `Department` (`ID`, `NAME`) VALUES
 ('D001', '内科'),
 ('D002', '外科'),
 ('D003', '儿科');

INSERT IGNORE INTO `Doctor` (`ID`, `EMPLOYEENO`, `NAME`, `DEPARTMENT_ID`) VALUES
 ('DOC001', 'EMP001', '张伟', 'D001'),
 ('DOC002', 'EMP002', '李娜', 'D002'),
 ('DOC003', 'EMP003', '赵敏', 'D003');

INSERT IGNORE INTO `Patient`
 (`ID`, `ID_CARD`, `NAME`, `SEX`, `DOB`, `HEIGHT`, `WEIGHT`, `MOBILEPHONE`, `AGE`, `CREATEDTIMESTAMP`) VALUES
 ('P001', '440101199005120011', '张伟', 1, '1990-05-12', 175.0, 70.5, '13800138001', 36, '2026-11-23 09:00:00'),
 ('P002', '440101199808230022', '李娜', 0, '1998-08-23', 162.0, 52.0, '13800138002', 28, '2026-11-23 09:05:00'),
 ('P003', '440101197501300033', '王强', 1, '1975-01-30', 170.0, 78.0, '13800138003', 51, '2026-11-23 09:10:00');

-- History 初始为空；登录、新增、修改、删除患者时由程序自动写入。
