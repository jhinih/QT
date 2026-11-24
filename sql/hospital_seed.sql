-- =============================================================
-- 示例数据（MySQL / SQLite 通用）
-- Navicat 中执行完 hospital_schema.sql 后执行本文件；
-- Qt 程序首次运行时也会在 User 表为空时自动写入相同数据。
-- 默认登录账号：admin / 123456
-- =============================================================

INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) VALUES
 ('U001', '系统管理员', 'admin', '123456');

INSERT INTO Department (ID, NAME) VALUES
 ('D001', '内科'),
 ('D002', '外科'),
 ('D003', '儿科');

INSERT INTO Doctor (ID, EMPLOYEENO, NAME, DEPARTMENT_ID) VALUES
 ('DOC001', 'EMP001', '张伟', 'D001'),
 ('DOC002', 'EMP002', '李娜', 'D002'),
 ('DOC003', 'EMP003', '赵敏', 'D003');

INSERT INTO Patient (ID, ID_CARD, NAME, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE, CREATEDTIMESTAMP) VALUES
 ('P001', '440101199005120011', '张伟', 1, '1990-05-12', 175.0, 70.5, '13800138001', 36, '2026-11-23 09:00:00'),
 ('P002', '440101199808230022', '李娜', 0, '1998-08-23', 162.0, 52.0, '13800138002', 28, '2026-11-23 09:05:00'),
 ('P003', '440101197501300033', '王强', 1, '1975-01-30', 170.0, 78.0, '13800138003', 51, '2026-11-23 09:10:00');

-- History 表初始为空，登录、新增、修改、删除患者时由程序自动写入。
