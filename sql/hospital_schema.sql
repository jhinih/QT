-- =============================================================
-- 医院诊疗系统用户信息管理应用 —— 数据库设计（Navicat / MySQL 8）
-- 课程：Qt应用程序开发  实验三：QtSQL数据库模块与View-Model结构的使用
-- 参考：实验指导书给出的 5 张表结构（字段长度已按实际需要调整）
-- 用法：Navicat 中新建数据库 hospital_clinic，字符集 utf8mb4，
--       然后在本库中执行本脚本；再执行 hospital_seed.sql 导入示例数据。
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
