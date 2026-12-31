-- Shared DriveFlow Oracle 11g XE schema reference.
-- Run as the schema owner only when creating a new, empty schema.
-- The current ALBARAA schema is already installed and populated.

CREATE TABLE service_provider (
    provider_id NUMBER NOT NULL,
    provider_name VARCHAR2(160 CHAR) NOT NULL,
    phone VARCHAR2(40 CHAR), email VARCHAR2(254 CHAR), address VARCHAR2(500 CHAR),
    is_active CHAR(1) DEFAULT 'Y' NOT NULL,
    CONSTRAINT pk_service_provider PRIMARY KEY(provider_id),
    CONSTRAINT ck_service_provider_active CHECK(is_active IN ('Y','N'))
);
CREATE TABLE vehicle (
    vehicle_id NUMBER NOT NULL,
    registration_no VARCHAR2(24 CHAR) NOT NULL,
    make VARCHAR2(80 CHAR) NOT NULL,
    model VARCHAR2(100 CHAR) NOT NULL,
    category VARCHAR2(24 CHAR) NOT NULL,
    model_year NUMBER(4) NOT NULL,
    daily_rate NUMBER(12,3) DEFAULT 0 NOT NULL,
    mileage_km NUMBER(12) DEFAULT 0 NOT NULL,
    fuel_type VARCHAR2(20 CHAR) NOT NULL,
    transmission VARCHAR2(20 CHAR) NOT NULL,
    seat_count NUMBER(2) NOT NULL,
    condition_status VARCHAR2(24 CHAR) DEFAULT 'OPERATIONAL' NOT NULL,
    description VARCHAR2(2000 CHAR),
    is_active CHAR(1) DEFAULT 'Y' NOT NULL,
    created_at TIMESTAMP DEFAULT SYSTIMESTAMP NOT NULL,
    CONSTRAINT pk_vehicle PRIMARY KEY(vehicle_id),
    CONSTRAINT uq_vehicle_registration UNIQUE(registration_no),
    CONSTRAINT ck_vehicle_category CHECK(category IN ('ECONOMY','COMPACT','SEDAN','SUV','VAN','LUXURY','OTHER')),
    CONSTRAINT ck_vehicle_year CHECK(model_year BETWEEN 1950 AND 2100),
    CONSTRAINT ck_vehicle_rate CHECK(daily_rate>=0),
    CONSTRAINT ck_vehicle_mileage CHECK(mileage_km>=0),
    CONSTRAINT ck_vehicle_fuel CHECK(fuel_type IN ('PETROL','DIESEL','HYBRID','ELECTRIC','OTHER')),
    CONSTRAINT ck_vehicle_transmission CHECK(transmission IN ('MANUAL','AUTOMATIC','OTHER')),
    CONSTRAINT ck_vehicle_seats CHECK(seat_count BETWEEN 1 AND 99),
    CONSTRAINT ck_vehicle_condition CHECK(condition_status IN ('OPERATIONAL','OUT_OF_SERVICE','UNDER_MAINTENANCE')),
    CONSTRAINT ck_vehicle_active CHECK(is_active IN ('Y','N'))
);
CREATE TABLE customer (
    customer_id NUMBER NOT NULL,
    first_name VARCHAR2(100 CHAR) NOT NULL,
    last_name VARCHAR2(100 CHAR) NOT NULL,
    email VARCHAR2(254 CHAR), phone VARCHAR2(40 CHAR) NOT NULL,
    address VARCHAR2(500 CHAR), licence_number VARCHAR2(80 CHAR) NOT NULL,
    licence_country CHAR(2) DEFAULT 'TN' NOT NULL,
    licence_expiry DATE NOT NULL,
    registered_at TIMESTAMP DEFAULT SYSTIMESTAMP NOT NULL,
    is_active CHAR(1) DEFAULT 'Y' NOT NULL,
    CONSTRAINT pk_customer PRIMARY KEY(customer_id),
    CONSTRAINT uq_customer_licence UNIQUE(licence_number),
    CONSTRAINT ck_customer_active CHECK(is_active IN ('Y','N'))
);
CREATE TABLE reservation (
    reservation_id NUMBER NOT NULL,
    reservation_code VARCHAR2(32 CHAR) NOT NULL,
    customer_id NUMBER NOT NULL, vehicle_id NUMBER NOT NULL,
    start_date DATE NOT NULL, end_date DATE NOT NULL,
    agreed_daily_rate NUMBER(12,3) NOT NULL, total_price NUMBER(12,3) NOT NULL,
    status VARCHAR2(16 CHAR) DEFAULT 'PENDING' NOT NULL,
    created_at TIMESTAMP DEFAULT SYSTIMESTAMP NOT NULL,
    actual_pickup_at TIMESTAMP, actual_return_at TIMESTAMP,
    CONSTRAINT pk_reservation PRIMARY KEY(reservation_id),
    CONSTRAINT uq_reservation_code UNIQUE(reservation_code),
    CONSTRAINT fk_reservation_customer FOREIGN KEY(customer_id) REFERENCES customer(customer_id),
    CONSTRAINT fk_reservation_vehicle FOREIGN KEY(vehicle_id) REFERENCES vehicle(vehicle_id),
    CONSTRAINT ck_reservation_dates CHECK(start_date<end_date),
    CONSTRAINT ck_reservation_rate CHECK(agreed_daily_rate>=0),
    CONSTRAINT ck_reservation_total CHECK(total_price>=0),
    CONSTRAINT ck_reservation_status CHECK(status IN ('PENDING','CONFIRMED','ACTIVE','COMPLETED','CANCELLED'))
);
CREATE TABLE maintenance (
    maintenance_id NUMBER NOT NULL, vehicle_id NUMBER NOT NULL, provider_id NUMBER,
    work_type VARCHAR2(24 CHAR) NOT NULL, summary VARCHAR2(300 CHAR) NOT NULL,
    status VARCHAR2(16 CHAR) DEFAULT 'SCHEDULED' NOT NULL,
    planned_start DATE NOT NULL, planned_end DATE NOT NULL, actual_start DATE, actual_end DATE,
    service_mileage_km NUMBER(12), due_mileage_km NUMBER(12),
    cost NUMBER(12,3) DEFAULT 0 NOT NULL, notes VARCHAR2(2000 CHAR),
    created_at TIMESTAMP DEFAULT SYSTIMESTAMP NOT NULL,
    CONSTRAINT pk_maintenance PRIMARY KEY(maintenance_id),
    CONSTRAINT fk_maintenance_vehicle FOREIGN KEY(vehicle_id) REFERENCES vehicle(vehicle_id),
    CONSTRAINT fk_maintenance_provider FOREIGN KEY(provider_id) REFERENCES service_provider(provider_id),
    CONSTRAINT ck_maintenance_type CHECK(work_type IN ('PREVENTIVE','REPAIR','INSPECTION','OTHER')),
    CONSTRAINT ck_maintenance_status CHECK(status IN ('SCHEDULED','IN_PROGRESS','COMPLETED','CANCELLED')),
    CONSTRAINT ck_maintenance_plan_dates CHECK(planned_start<planned_end),
    CONSTRAINT ck_maintenance_actual_dates CHECK(actual_start IS NULL OR actual_end IS NULL OR actual_start<actual_end),
    CONSTRAINT ck_maintenance_mileage CHECK(service_mileage_km IS NULL OR service_mileage_km>=0),
    CONSTRAINT ck_maintenance_due_mileage CHECK(due_mileage_km IS NULL OR due_mileage_km>=0),
    CONSTRAINT ck_maintenance_cost CHECK(cost>=0)
);
CREATE TABLE incident (
    incident_id NUMBER NOT NULL, vehicle_id NUMBER NOT NULL, maintenance_id NUMBER,
    occurred_at TIMESTAMP NOT NULL, category VARCHAR2(32 CHAR) NOT NULL,
    severity VARCHAR2(12 CHAR) NOT NULL, description VARCHAR2(2000 CHAR) NOT NULL,
    status VARCHAR2(16 CHAR) DEFAULT 'OPEN' NOT NULL, estimated_cost NUMBER(12,3),
    created_at TIMESTAMP DEFAULT SYSTIMESTAMP NOT NULL,
    CONSTRAINT pk_incident PRIMARY KEY(incident_id),
    CONSTRAINT fk_incident_vehicle FOREIGN KEY(vehicle_id) REFERENCES vehicle(vehicle_id),
    CONSTRAINT fk_incident_maintenance FOREIGN KEY(maintenance_id) REFERENCES maintenance(maintenance_id),
    CONSTRAINT ck_incident_severity CHECK(severity IN ('LOW','MEDIUM','HIGH','CRITICAL')),
    CONSTRAINT ck_incident_status CHECK(status IN ('OPEN','INVESTIGATING','RESOLVED','CLOSED')),
    CONSTRAINT ck_incident_cost CHECK(estimated_cost IS NULL OR estimated_cost>=0)
);

CREATE SEQUENCE service_provider_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE vehicle_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE customer_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE reservation_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE maintenance_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;
CREATE SEQUENCE incident_seq START WITH 1 INCREMENT BY 1 NOCACHE NOCYCLE;

CREATE OR REPLACE TRIGGER trg_service_provider_bi BEFORE INSERT ON service_provider FOR EACH ROW WHEN (NEW.provider_id IS NULL)
BEGIN SELECT service_provider_seq.NEXTVAL INTO :NEW.provider_id FROM dual; END;
/
CREATE OR REPLACE TRIGGER trg_vehicle_bi BEFORE INSERT ON vehicle FOR EACH ROW WHEN (NEW.vehicle_id IS NULL)
BEGIN SELECT vehicle_seq.NEXTVAL INTO :NEW.vehicle_id FROM dual; END;
/
CREATE OR REPLACE TRIGGER trg_customer_bi BEFORE INSERT ON customer FOR EACH ROW WHEN (NEW.customer_id IS NULL)
BEGIN SELECT customer_seq.NEXTVAL INTO :NEW.customer_id FROM dual; END;
/
CREATE OR REPLACE TRIGGER trg_reservation_bi BEFORE INSERT ON reservation FOR EACH ROW WHEN (NEW.reservation_id IS NULL)
BEGIN SELECT reservation_seq.NEXTVAL INTO :NEW.reservation_id FROM dual; END;
/
CREATE OR REPLACE TRIGGER trg_maintenance_bi BEFORE INSERT ON maintenance FOR EACH ROW WHEN (NEW.maintenance_id IS NULL)
BEGIN SELECT maintenance_seq.NEXTVAL INTO :NEW.maintenance_id FROM dual; END;
/
CREATE OR REPLACE TRIGGER trg_incident_bi BEFORE INSERT ON incident FOR EACH ROW WHEN (NEW.incident_id IS NULL)
BEGIN SELECT incident_seq.NEXTVAL INTO :NEW.incident_id FROM dual; END;
/

CREATE INDEX ix_vehicle_category_condition ON vehicle(category,condition_status,is_active);
CREATE INDEX ix_vehicle_make_model ON vehicle(make,model);
CREATE INDEX ix_customer_name ON customer(last_name,first_name);
CREATE INDEX ix_customer_licence_expiry ON customer(licence_expiry,is_active);
CREATE INDEX ix_reservation_vehicle_period ON reservation(vehicle_id,status,start_date,end_date);
CREATE INDEX ix_reservation_customer_date ON reservation(customer_id,start_date);
CREATE INDEX ix_maintenance_vehicle_period ON maintenance(vehicle_id,status,planned_start,planned_end);
CREATE INDEX ix_maintenance_status_start ON maintenance(status,planned_start);
CREATE INDEX ix_incident_vehicle_time ON incident(vehicle_id,occurred_at);
CREATE INDEX ix_incident_status_time ON incident(status,occurred_at);
