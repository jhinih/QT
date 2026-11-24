-- =============================================================
-- 同一套表结构的 SQLite 版本（程序运行时自动执行，免安装 MySQL/Navicat）
-- Qt 通过 QSQLITE 驱动打开 hospital.db 后由 DatabaseManager::initSchema()
-- 逐条执行本文件中的语句；字段、类型、约束与 MySQL 版保持一致。
-- =============================================================

CREATE TABLE IF NOT EXISTS "User" (
    "ID"       TEXT NOT NULL PRIMARY KEY,
    "FULLNAME" TEXT NOT NULL,
    "USERNAME" TEXT NOT NULL UNIQUE,
    "PASSWORD" TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS "Department" (
    "ID"   TEXT NOT NULL PRIMARY KEY,
    "NAME" TEXT NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS "Doctor" (
    "ID"            TEXT NOT NULL PRIMARY KEY,
    "EMPLOYEENO"    TEXT NOT NULL UNIQUE,
    "NAME"          TEXT NOT NULL,
    "DEPARTMENT_ID" TEXT,
    FOREIGN KEY ("DEPARTMENT_ID") REFERENCES "Department"("ID") ON DELETE SET NULL ON UPDATE CASCADE
);

CREATE TABLE IF NOT EXISTS "Patient" (
    "ID"               TEXT NOT NULL PRIMARY KEY,
    "ID_CARD"          TEXT UNIQUE,
    "NAME"             TEXT NOT NULL,
    "SEX"              INTEGER,
    "DOB"              TEXT,
    "HEIGHT"           REAL,
    "WEIGHT"           REAL,
    "MOBILEPHONE"      TEXT,
    "AGE"              INTEGER,
    "CREATEDTIMESTAMP" TEXT
);

CREATE TABLE IF NOT EXISTS "History" (
    "ID"        TEXT NOT NULL PRIMARY KEY,
    "USER_ID"   TEXT,
    "EVENT"     TEXT,
    "TIMESTAMP" TEXT,
    FOREIGN KEY ("USER_ID") REFERENCES "User"("ID") ON DELETE SET NULL ON UPDATE CASCADE
);
