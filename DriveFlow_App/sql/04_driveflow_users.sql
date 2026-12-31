-- DriveFlow: user accounts, roles, and permissions for the complete application.
-- Run once, after the shared schema, in the same Oracle account. In SQL Developer: F5 (Run Script).
-- If Oracle answers ORA-01950 (no privileges on tablespace), connect as SYSTEM, run this line, and start again:
--   ALTER USER your_account DEFAULT TABLESPACE users QUOTA UNLIMITED ON users;
-- No user is created here. The application asks for the administrator account at its first start.
-- Passwords are never stored: password_hash is a salted PBKDF2-SHA256 value.

CREATE TABLE app_role (
    role_id NUMBER NOT NULL,
    role_name VARCHAR2(60 CHAR) NOT NULL,
    is_admin CHAR(1) DEFAULT 'N' NOT NULL,
    CONSTRAINT pk_app_role PRIMARY KEY (role_id),
    CONSTRAINT uq_app_role_name UNIQUE (role_name),
    CONSTRAINT ck_app_role_admin CHECK (is_admin IN ('Y', 'N'))
);

-- VIEW: read, export, print. EDIT: also add and change. FULL: also archive, delete, and cancel.
-- A module without a row is hidden from the role.
CREATE TABLE app_role_permission (
    role_id NUMBER NOT NULL,
    module_name VARCHAR2(20 CHAR) NOT NULL,
    permission VARCHAR2(8 CHAR) NOT NULL,
    CONSTRAINT pk_app_role_permission PRIMARY KEY (role_id, module_name),
    CONSTRAINT fk_app_permission_role FOREIGN KEY (role_id) REFERENCES app_role(role_id),
    CONSTRAINT ck_app_permission_module CHECK (module_name IN ('VEHICLES','CUSTOMERS','RESERVATIONS','MAINTENANCE','INCIDENTS','PROVIDERS')),
    CONSTRAINT ck_app_permission_value CHECK (permission IN ('VIEW','EDIT','FULL'))
);

CREATE TABLE app_user (
    user_id NUMBER NOT NULL,
    username VARCHAR2(40 CHAR) NOT NULL,
    full_name VARCHAR2(120 CHAR) NOT NULL,
    role_id NUMBER NOT NULL,
    password_hash VARCHAR2(64 CHAR) NOT NULL,
    password_salt VARCHAR2(32 CHAR) NOT NULL,
    hash_iterations NUMBER(9) NOT NULL,
    must_change_password CHAR(1) DEFAULT 'Y' NOT NULL,
    is_active CHAR(1) DEFAULT 'Y' NOT NULL,
    failed_attempts NUMBER(3) DEFAULT 0 NOT NULL,
    locked_until DATE,
    last_login_at DATE,
    created_at DATE DEFAULT SYSDATE NOT NULL,
    CONSTRAINT pk_app_user PRIMARY KEY (user_id),
    CONSTRAINT uq_app_user_username UNIQUE (username),
    CONSTRAINT fk_app_user_role FOREIGN KEY (role_id) REFERENCES app_role(role_id),
    CONSTRAINT ck_app_user_lowercase CHECK (username = LOWER(username)),
    CONSTRAINT ck_app_user_change CHECK (must_change_password IN ('Y', 'N')),
    CONSTRAINT ck_app_user_active CHECK (is_active IN ('Y', 'N'))
);

CREATE SEQUENCE app_role_seq START WITH 100 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE app_user_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;

INSERT INTO app_role (role_id, role_name, is_admin) VALUES (1, 'Administrator', 'Y');
INSERT INTO app_role (role_id, role_name) VALUES (2, 'Manager');
INSERT INTO app_role (role_id, role_name) VALUES (3, 'Rental agent');
INSERT INTO app_role (role_id, role_name) VALUES (4, 'Workshop');
INSERT INTO app_role (role_id, role_name) VALUES (5, 'Viewer');

INSERT INTO app_role_permission (role_id, module_name, permission)
SELECT r.role_id, r.module_name, r.permission FROM (
    SELECT 2 role_id, 'VEHICLES' module_name, 'FULL' permission FROM dual UNION ALL
    SELECT 2, 'CUSTOMERS', 'FULL' FROM dual UNION ALL
    SELECT 2, 'RESERVATIONS', 'FULL' FROM dual UNION ALL
    SELECT 2, 'MAINTENANCE', 'FULL' FROM dual UNION ALL
    SELECT 2, 'INCIDENTS', 'FULL' FROM dual UNION ALL
    SELECT 2, 'PROVIDERS', 'FULL' FROM dual UNION ALL
    SELECT 3, 'VEHICLES', 'VIEW' FROM dual UNION ALL
    SELECT 3, 'CUSTOMERS', 'EDIT' FROM dual UNION ALL
    SELECT 3, 'RESERVATIONS', 'FULL' FROM dual UNION ALL
    SELECT 3, 'INCIDENTS', 'EDIT' FROM dual UNION ALL
    SELECT 4, 'VEHICLES', 'VIEW' FROM dual UNION ALL
    SELECT 4, 'MAINTENANCE', 'FULL' FROM dual UNION ALL
    SELECT 4, 'INCIDENTS', 'EDIT' FROM dual UNION ALL
    SELECT 4, 'PROVIDERS', 'EDIT' FROM dual UNION ALL
    SELECT 5, 'VEHICLES', 'VIEW' FROM dual UNION ALL
    SELECT 5, 'CUSTOMERS', 'VIEW' FROM dual UNION ALL
    SELECT 5, 'RESERVATIONS', 'VIEW' FROM dual UNION ALL
    SELECT 5, 'MAINTENANCE', 'VIEW' FROM dual UNION ALL
    SELECT 5, 'INCIDENTS', 'VIEW' FROM dual UNION ALL
    SELECT 5, 'PROVIDERS', 'VIEW' FROM dual
) r;

COMMIT;
