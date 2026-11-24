# -*- coding: utf-8 -*-
"""
数据库设计独立验证脚本（不需要安装 Qt，Python 标准库即可运行）

用途：对应实验报告「数据验证 / 异常测试」要求，用与 Qt 程序完全相同的
      hospital_sqlite.sql + hospital_seed.sql 在真实 SQLite 引擎上跑一遍，
      逐项验证登录、查询、新增、修改、删除、数据一致性与边界场景。

运行： python tools/verify_database.py
输出： 控制台打印「场景 / 操作 / 期望 / 实际 / 结论」表格，可直接截图放进实验报告。
"""
import os
import sqlite3
import sys

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SQL_DIR = os.path.join(BASE, "sql")

rows = []


def check(scene, action, expect, actual):
    ok = (expect == actual)
    rows.append((scene, action, str(expect), str(actual), "通过" if ok else "需复核"))
    return ok


def main():
    schema = open(os.path.join(SQL_DIR, "hospital_sqlite.sql"), encoding="utf-8").read()
    seed = open(os.path.join(SQL_DIR, "hospital_seed.sql"), encoding="utf-8").read()

    conn = sqlite3.connect(":memory:")
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA foreign_keys = ON")
    conn.executescript(schema)
    conn.executescript(seed)

    # --- 1. 建表结构 ---
    tables = [r[0] for r in conn.execute(
        "SELECT name FROM sqlite_master WHERE type='table' ORDER BY name").fetchall()]
    check("数据库设计", "建表", "Department, Doctor, History, Patient, User", ", ".join(tables))
    cols = [r[1] for r in conn.execute("PRAGMA table_info(Patient)").fetchall()]
    check("数据库设计", "Patient 字段", "10 列", "%d 列" % len(cols))

    # --- 2. 登录凭据（对应 QSqlQuery 通用查询） ---
    def login(username, password):
        cur = conn.execute(
            "SELECT ID, FULLNAME FROM User WHERE USERNAME = ? AND PASSWORD = ?",
            (username, password))
        return cur.fetchone()

    r = login("admin", "123456")
    check("登录检测", "admin / 123456", "系统管理员", r["FULLNAME"] if r else "无匹配")
    check("登录检测", "admin / wrongpwd 被正确拒绝", 0, 1 if login("admin", "wrongpwd") else 0)
    check("登录检测", "空用户名被正确拒绝", 0, 1 if login("", "123456") else 0)

    # --- 3. 查询无结果 ---
    cur = conn.execute(
        "SELECT ID, NAME FROM Patient WHERE NAME LIKE ? OR ID LIKE ? OR ID_CARD LIKE ?",
        ("%不存在的人%", "%不存在的人%", "%不存在的人%"))
    check("查询边界", "关键字「不存在的人」", 0, len(cur.fetchall()))

    # --- 4. 新增：必要字段检查（对应界面必填校验 + 数据库约束） ---
    try:
        conn.execute("INSERT INTO Patient (ID, NAME) VALUES (?, ?)", ("P999", None))
        conn.commit()
        check("新增约束", "NAME 为空时被数据库拒绝", 1, 0)
    except sqlite3.IntegrityError:
        conn.rollback()
        check("新增约束", "NAME 为空时被数据库拒绝", 1, 1)

    try:
        conn.execute("INSERT INTO Patient (ID, ID_CARD, NAME) VALUES (?, ?, ?)",
                     ("P004", "440101199005120011", "重复身份证"))
        conn.commit()
        check("新增约束", "身份证重复被唯一约束拒绝", 1, 0)
    except sqlite3.IntegrityError:
        conn.rollback()
        check("新增约束", "身份证重复被唯一约束拒绝", 1, 1)

    # --- 5. 新增一条完整记录（对应界面「添加」） ---
    conn.execute(
        "INSERT INTO Patient (ID, ID_CARD, NAME, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE, CREATEDTIMESTAMP) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        ("P004", "440101200001010044", "测试患者", 1, "2000-01-01", 180.0, 75.0,
         "13800138004", 26, "2026-11-23 10:00:00"))
    conn.execute("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (?, ?, ?, ?)",
                 ("H001", "U001", "新增患者 P004 测试患者", "2026-11-23 10:00:00"))
    conn.commit()
    total = conn.execute("SELECT COUNT(*) FROM Patient").fetchone()[0]
    check("新增记录", "新增后 Patient 总行数", 4, total)

    # --- 6. 查询（对应界面「查找」） ---
    cur = conn.execute(
        "SELECT ID, NAME, MOBILEPHONE FROM Patient WHERE NAME LIKE ? OR ID LIKE ? OR ID_CARD LIKE ? OR MOBILEPHONE LIKE ?",
        ("%测试%", "%测试%", "%测试%", "%测试%"))
    found = cur.fetchall()
    check("查询操作", "按「测试」模糊查找命中", 1, len(found))

    # --- 7. 修改 + 刷新（对应界面「修改」后的 TableView 刷新） ---
    conn.execute("UPDATE Patient SET NAME = ?, WEIGHT = ?, AGE = ? WHERE ID = ?",
                 ("测试患者（已修改）", 76.5, 26, "P004"))
    conn.execute("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (?, ?, ?, ?)",
                 ("H002", "U001", "修改患者 P004", "2026-11-23 10:01:00"))
    conn.commit()
    refreshed = conn.execute("SELECT NAME, WEIGHT FROM Patient WHERE ID = ?", ("P004",)).fetchone()
    check("修改后刷新", "重新 SELECT 得到新值", "测试患者（已修改） / 76.5",
          "%s / %s" % (refreshed["NAME"], refreshed["WEIGHT"]))

    # --- 8. 删除确认后删除 ---
    conn.execute("DELETE FROM Patient WHERE ID = ?", ("P004",))
    conn.execute("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (?, ?, ?, ?)",
                 ("H003", "U001", "删除患者 P004", "2026-11-23 10:02:00"))
    conn.commit()
    left = conn.execute("SELECT COUNT(*) FROM Patient WHERE ID = ?", ("P004",)).fetchone()[0]
    check("删除确认", "删除后按 ID 查询", 0, left)

    # --- 9. 连续增删改查后数据一致性 ---
    patient_cnt = conn.execute("SELECT COUNT(*) FROM Patient").fetchone()[0]
    history_cnt = conn.execute("SELECT COUNT(*) FROM History").fetchone()[0]
    check("数据一致性", "Patient 最终行数", 3, patient_cnt)
    check("数据一致性", "History 操作记录条数", 3, history_cnt)
    orphan = conn.execute(
        "SELECT COUNT(*) FROM History h LEFT JOIN User u ON h.USER_ID = u.ID WHERE u.ID IS NULL"
    ).fetchone()[0]
    check("数据一致性", "操作记录外键无孤立行", 0, orphan)

    # --- 10. 外键关联（Doctor -> Department） ---
    joined = conn.execute(
        "SELECT d.NAME, p.NAME FROM Doctor d JOIN Department p ON d.DEPARTMENT_ID = p.ID ORDER BY d.ID"
    ).fetchall()
    check("关联查询", "医生关联科室", "张伟/内科, 李娜/外科, 赵敏/儿科",
          ", ".join("%s/%s" % (r[0], r[1]) for r in joined))

    conn.close()

    # --- 输出表格 ---
    w = [max(len(str(r[i])) for r in [("场景", "操作", "期望", "实际", "结论")] + rows) for i in range(5)]
    line = "+" + "+".join("-" * (x + 2) for x in w) + "+"

    def fmt(r):
        return "| " + " | ".join(str(r[i]).ljust(w[i]) for i in range(5)) + " |"

    print(line)
    print(fmt(("场景", "操作", "期望", "实际", "结论")))
    print(line)
    for r in rows:
        print(fmt(r))
    print(line)
    passed = sum(1 for r in rows if r[4] == "通过")
    print("共 %d 项验证，全部通过：%d 项" % (len(rows), passed))
    return 0 if passed == len(rows) else 1


if __name__ == "__main__":
    sys.exit(main())
