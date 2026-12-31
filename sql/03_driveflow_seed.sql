-- DriveFlow sample data for Oracle 11g XE. Synthetic records only.
-- Run as the schema owner, after the shared schema script (in SQL Developer: F5, Run Script).
-- Safe to run again: each row is found by its natural key and is added only when missing.
-- Existing rows are never changed or deleted.

MERGE INTO service_provider t USING (
    SELECT 'Garage Central Tunis' provider_name, '+216 71 000 101' phone, 'contact@garage-central.example.com' email, '14 avenue de Carthage, Tunis' address FROM dual UNION ALL
    SELECT 'Auto Service Lac', '+216 71 000 102', 'atelier@autoservice-lac.example.com', '8 rue du Lac Victoria, Tunis' FROM dual UNION ALL
    SELECT 'Sousse Meca Plus', '+216 73 000 103', 'info@sousse-meca.example.com', '22 route de Monastir, Sousse' FROM dual UNION ALL
    SELECT 'Sfax Pneus Services', '+216 74 000 104', 'pneus@sfax-pneus.example.com', '5 route de Gabes, Sfax' FROM dual UNION ALL
    SELECT 'Carrosserie El Menzah', '+216 71 000 105', 'devis@carrosserie-menzah.example.com', '31 rue des Oliviers, El Menzah' FROM dual UNION ALL
    SELECT 'Clim Auto Nabeul', '+216 72 000 106', 'contact@clim-nabeul.example.com', '9 avenue Habib Thameur, Nabeul' FROM dual
) s ON (t.provider_name = s.provider_name)
WHEN NOT MATCHED THEN INSERT (provider_name, phone, email, address)
VALUES (s.provider_name, s.phone, s.email, s.address);

MERGE INTO vehicle t USING (
    SELECT 'TN-1234' registration_no, 'Toyota' make, 'Corolla' model, 'SEDAN' category, 2022 model_year, 120.000 daily_rate, 45200 mileage_km, 'PETROL' fuel_type, 'AUTOMATIC' transmission, 5 seat_count, 'OPERATIONAL' condition_status, 'Reference sedan, regular customers.' description, 'Y' is_active FROM dual UNION ALL
    SELECT 'TN-5678', 'Dacia', 'Sandero', 'ECONOMY', 2020, 75.000, 88400, 'PETROL', 'MANUAL', 5, 'OUT_OF_SERVICE', 'Waiting for a gearbox replacement.', 'Y' FROM dual UNION ALL
    SELECT 'TN-2201', 'Peugeot', '208', 'COMPACT', 2023, 95.000, 21800, 'PETROL', 'MANUAL', 5, 'OPERATIONAL', 'Rear bumper replaced in October 2026.', 'Y' FROM dual UNION ALL
    SELECT 'TN-3312', 'Renault', 'Clio', 'ECONOMY', 2021, 85.000, 53900, 'DIESEL', 'MANUAL', 5, 'OPERATIONAL', NULL, 'Y' FROM dual UNION ALL
    SELECT 'TN-4423', 'Hyundai', 'Tucson', 'SUV', 2023, 190.000, 30150, 'HYBRID', 'AUTOMATIC', 5, 'OPERATIONAL', 'Panoramic roof.', 'Y' FROM dual UNION ALL
    SELECT 'TN-5534', 'Volkswagen', 'Transporter', 'VAN', 2019, 210.000, 112600, 'DIESEL', 'MANUAL', 9, 'UNDER_MAINTENANCE', 'Nine-seat minibus.', 'Y' FROM dual UNION ALL
    SELECT 'TN-6645', 'Mercedes-Benz', 'E-Class', 'LUXURY', 2024, 420.000, 12300, 'DIESEL', 'AUTOMATIC', 5, 'OPERATIONAL', 'Business and event rentals.', 'Y' FROM dual UNION ALL
    SELECT 'TN-7756', 'Renault', 'Zoe', 'COMPACT', 2022, 110.000, 26700, 'ELECTRIC', 'AUTOMATIC', 5, 'OPERATIONAL', 'Charging cable stored in the boot.', 'Y' FROM dual UNION ALL
    SELECT 'TN-8867', 'Kia', 'Sportage', 'SUV', 2021, 175.000, 61200, 'DIESEL', 'AUTOMATIC', 5, 'OPERATIONAL', NULL, 'Y' FROM dual UNION ALL
    SELECT 'TN-9978', 'Fiat', '500', 'ECONOMY', 2016, 60.000, 143800, 'PETROL', 'MANUAL', 4, 'OUT_OF_SERVICE', 'Retired from the fleet after an engine failure.', 'N' FROM dual UNION ALL
    SELECT 'TN-1089', 'Citroen', 'C3', 'COMPACT', 2025, 98.000, 1200, 'PETROL', 'MANUAL', 5, 'OPERATIONAL', 'New arrival, no history yet.', 'Y' FROM dual UNION ALL
    SELECT 'TN-1190', 'Seat', 'Ibiza', 'ECONOMY', 2025, 88.000, 900, 'PETROL', 'MANUAL', 5, 'OPERATIONAL', 'New arrival, no history yet.', 'Y' FROM dual
) s ON (t.registration_no = s.registration_no)
WHEN NOT MATCHED THEN INSERT (registration_no, make, model, category, model_year, daily_rate, mileage_km, fuel_type, transmission, seat_count, condition_status, description, is_active)
VALUES (s.registration_no, s.make, s.model, s.category, s.model_year, s.daily_rate, s.mileage_km, s.fuel_type, s.transmission, s.seat_count, s.condition_status, s.description, s.is_active);

MERGE INTO customer t USING (
    SELECT 'Amira' first_name, 'Ben Salem' last_name, 'amira.bensalem@example.com' email, '+216 20 000 201' phone, '12 rue de Marseille, Tunis' address, '07/100001' licence_number, 'TN' licence_country, DATE '2029-05-18' licence_expiry, 'Y' is_active FROM dual UNION ALL
    SELECT 'Yassine', 'Gharbi', 'yassine.gharbi@example.com', '+216 20 000 202', '3 avenue de la Republique, Ariana', '08/100002', 'TN', DATE '2026-06-30', 'Y' FROM dual UNION ALL
    SELECT 'Sarra', 'Mansouri', 'sarra.mansouri@example.com', '+216 20 000 203', '45 rue Ibn Khaldoun, Sousse', '09/100003', 'TN', DATE '2027-01-05', 'Y' FROM dual UNION ALL
    SELECT 'Mehdi', 'Trabelsi', 'mehdi.trabelsi@example.com', '+216 20 000 204', '7 rue des Jasmins, La Marsa', '10/100004', 'TN', DATE '2030-03-11', 'Y' FROM dual UNION ALL
    SELECT 'Ines', 'Jaziri', 'ines.jaziri@example.com', '+216 20 000 205', '18 avenue Farhat Hached, Sfax', '11/100005', 'TN', DATE '2028-09-24', 'Y' FROM dual UNION ALL
    SELECT 'Karim', 'Bouazizi', NULL, '+216 20 000 206', '2 rue de Bizerte, Nabeul', '12/100006', 'TN', DATE '2027-08-02', 'Y' FROM dual UNION ALL
    SELECT 'Nour', 'Khelifi', 'nour.khelifi@example.com', '+216 20 000 207', NULL, '13/100007', 'TN', DATE '2031-01-15', 'Y' FROM dual UNION ALL
    SELECT 'Marie', 'Dubois', 'marie.dubois@example.com', '+33 6 00 00 02 08', '10 rue des Lilas, Lyon', '14AB10008', 'FR', DATE '2029-11-30', 'Y' FROM dual UNION ALL
    SELECT 'Luca', 'Rossi', 'luca.rossi@example.com', '+39 320 000 0209', 'Via Roma 25, Palermo', 'U1A100009B', 'IT', DATE '2028-02-19', 'Y' FROM dual UNION ALL
    SELECT 'Hichem', 'Ayari', NULL, '+216 20 000 210', '60 rue de Kairouan, Monastir', '15/100010', 'TN', DATE '2026-11-20', 'N' FROM dual UNION ALL
    SELECT 'Salma', 'Chebbi', 'salma.chebbi@example.com', '+216 20 000 211', '4 rue de Sfax, Tunis', '16/100011', 'TN', DATE '2030-06-14', 'Y' FROM dual UNION ALL
    SELECT 'Omar', 'Hamdi', 'omar.hamdi@example.com', '+216 20 000 212', '27 avenue de Paris, Bizerte', '17/100012', 'TN', DATE '2029-02-03', 'Y' FROM dual
) s ON (t.licence_number = s.licence_number)
WHEN NOT MATCHED THEN INSERT (first_name, last_name, email, phone, address, licence_number, licence_country, licence_expiry, is_active)
VALUES (s.first_name, s.last_name, s.email, s.phone, s.address, s.licence_number, s.licence_country, s.licence_expiry, s.is_active);

-- End dates are exclusive; total_price = agreed_daily_rate x rental days.
MERGE INTO reservation t USING (
    SELECT d.reservation_code, c.customer_id, v.vehicle_id, d.start_date, d.end_date, d.rate, d.rate * (d.end_date - d.start_date) total_price, d.status, d.pickup, d.returned
    FROM (
        SELECT 'RES-2026-0001' reservation_code, '08/100002' licence, 'TN-3312' registration, DATE '2026-05-10' start_date, DATE '2026-05-13' end_date, 80.000 rate, 'COMPLETED' status, TIMESTAMP '2026-05-10 09:00:00' pickup, TIMESTAMP '2026-05-13 09:30:00' returned FROM dual UNION ALL
        SELECT 'RES-2026-0002', '15/100010', 'TN-9978', DATE '2026-08-01', DATE '2026-08-04', 60.000, 'COMPLETED', TIMESTAMP '2026-08-01 10:00:00', TIMESTAMP '2026-08-03 18:45:00' FROM dual UNION ALL
        SELECT 'RES-2026-0003', '10/100004', 'TN-5534', DATE '2026-09-14', DATE '2026-09-16', 210.000, 'COMPLETED', TIMESTAMP '2026-09-14 08:15:00', TIMESTAMP '2026-09-16 08:00:00' FROM dual UNION ALL
        SELECT 'RES-2026-0004', '09/100003', 'TN-2201', DATE '2026-10-05', DATE '2026-10-12', 95.000, 'COMPLETED', TIMESTAMP '2026-10-05 11:00:00', TIMESTAMP '2026-10-12 10:20:00' FROM dual UNION ALL
        SELECT 'RES-2026-0005', '07/100001', 'TN-1234', DATE '2026-11-02', DATE '2026-11-06', 115.000, 'COMPLETED', TIMESTAMP '2026-11-02 09:10:00', TIMESTAMP '2026-11-06 09:00:00' FROM dual UNION ALL
        SELECT 'RES-2026-0006', '10/100004', 'TN-2201', DATE '2026-12-10', DATE '2026-12-15', 95.000, 'ACTIVE', TIMESTAMP '2026-12-10 09:15:00', NULL FROM dual UNION ALL
        SELECT 'RES-2026-0007', '13/100007', 'TN-7756', DATE '2026-12-11', DATE '2026-12-14', 110.000, 'ACTIVE', TIMESTAMP '2026-12-11 10:00:00', NULL FROM dual UNION ALL
        SELECT 'RES-2026-0008', '07/100001', 'TN-1234', DATE '2026-12-14', DATE '2026-12-17', 120.000, 'CONFIRMED', NULL, NULL FROM dual UNION ALL
        SELECT 'RES-2026-0009', 'U1A100009B', 'TN-8867', DATE '2026-12-15', DATE '2026-12-19', 175.000, 'CANCELLED', NULL, NULL FROM dual UNION ALL
        SELECT 'RES-2026-0010', '12/100006', 'TN-3312', DATE '2026-12-18', DATE '2026-12-20', 85.000, 'PENDING', NULL, NULL FROM dual UNION ALL
        SELECT 'RES-2026-0011', '11/100005', 'TN-4423', DATE '2026-12-20', DATE '2026-12-27', 190.000, 'CONFIRMED', NULL, NULL FROM dual UNION ALL
        SELECT 'RES-2026-0012', '14AB10008', 'TN-6645', DATE '2026-12-22', DATE '2026-12-26', 420.000, 'CONFIRMED', NULL, NULL FROM dual UNION ALL
        SELECT 'RES-2027-0001', 'U1A100009B', 'TN-8867', DATE '2027-01-04', DATE '2027-01-08', 175.000, 'PENDING', NULL, NULL FROM dual
    ) d JOIN customer c ON c.licence_number = d.licence JOIN vehicle v ON v.registration_no = d.registration
) s ON (t.reservation_code = s.reservation_code)
WHEN NOT MATCHED THEN INSERT (reservation_code, customer_id, vehicle_id, start_date, end_date, agreed_daily_rate, total_price, status, actual_pickup_at, actual_return_at)
VALUES (s.reservation_code, s.customer_id, s.vehicle_id, s.start_date, s.end_date, s.rate, s.total_price, s.status, s.pickup, s.returned);

MERGE INTO maintenance t USING (
    SELECT v.vehicle_id, p.provider_id, d.work_type, d.summary, d.status, d.planned_start, d.planned_end, d.actual_start, d.actual_end, d.service_km, d.due_km, d.cost, d.notes
    FROM (
        SELECT 'TN-3312' registration, 'Sousse Meca Plus' provider, 'PREVENTIVE' work_type, 'Timing belt and water pump' summary, 'COMPLETED' status, DATE '2026-06-08' planned_start, DATE '2026-06-10' planned_end, DATE '2026-06-08' actual_start, DATE '2026-06-10' actual_end, 49800 service_km, 109800 due_km, 520.000 cost, 'Manufacturer interval.' notes FROM dual UNION ALL
        SELECT 'TN-9978', 'Clim Auto Nabeul', 'REPAIR', 'Air conditioning compressor', 'CANCELLED', DATE '2026-08-20', DATE '2026-08-21', NULL, NULL, NULL, NULL, 0.000, 'Cancelled: vehicle retired.' FROM dual UNION ALL
        SELECT 'TN-2201', 'Carrosserie El Menzah', 'REPAIR', 'Rear bumper replacement', 'COMPLETED', DATE '2026-10-19', DATE '2026-10-22', DATE '2026-10-19', DATE '2026-10-21', 20900, NULL, 390.000, 'Follows the parking collision of 11 October.' FROM dual UNION ALL
        SELECT 'TN-1234', 'Garage Central Tunis', 'PREVENTIVE', 'Oil and filter change', 'COMPLETED', DATE '2026-11-10', DATE '2026-11-11', DATE '2026-11-10', DATE '2026-11-11', 44900, 54900, 145.000, NULL FROM dual UNION ALL
        SELECT 'TN-7756', 'Auto Service Lac', 'INSPECTION', 'Traction battery health check', 'SCHEDULED', DATE '2026-12-01', DATE '2026-12-02', NULL, NULL, NULL, 27000, 90.000, 'Overdue: not yet carried out.' FROM dual UNION ALL
        SELECT 'TN-5534', 'Auto Service Lac', 'REPAIR', 'Brake discs and pads', 'IN_PROGRESS', DATE '2026-12-10', DATE '2026-12-14', DATE '2026-12-10', NULL, 112600, NULL, 680.000, 'Parts received.' FROM dual UNION ALL
        SELECT 'TN-5678', 'Garage Central Tunis', 'REPAIR', 'Gearbox replacement', 'SCHEDULED', DATE '2026-12-15', DATE '2026-12-19', NULL, NULL, 88400, NULL, 1450.000, 'Vehicle out of service until completed.' FROM dual UNION ALL
        SELECT 'TN-4423', 'Sfax Pneus Services', 'PREVENTIVE', 'Four new tyres and alignment', 'SCHEDULED', DATE '2027-01-05', DATE '2027-01-06', NULL, NULL, NULL, 32000, 760.000, NULL FROM dual UNION ALL
        SELECT 'TN-8867', 'Sousse Meca Plus', 'INSPECTION', 'Annual technical inspection', 'SCHEDULED', DATE '2027-01-12', DATE '2027-01-13', NULL, NULL, NULL, NULL, 60.000, NULL FROM dual
    ) d JOIN vehicle v ON v.registration_no = d.registration JOIN (
        SELECT provider_name, MIN(provider_id) provider_id FROM service_provider GROUP BY provider_name
    ) p ON p.provider_name = d.provider
) s ON (t.vehicle_id = s.vehicle_id AND t.summary = s.summary AND t.planned_start = s.planned_start)
WHEN NOT MATCHED THEN INSERT (vehicle_id, provider_id, work_type, summary, status, planned_start, planned_end, actual_start, actual_end, service_mileage_km, due_mileage_km, cost, notes)
VALUES (s.vehicle_id, s.provider_id, s.work_type, s.summary, s.status, s.planned_start, s.planned_end, s.actual_start, s.actual_end, s.service_km, s.due_km, s.cost, s.notes);

-- An incident is linked to a maintenance record when a repair followed.
MERGE INTO incident t USING (
    SELECT v.vehicle_id, (SELECT MIN(m.maintenance_id) FROM maintenance m WHERE m.vehicle_id = v.vehicle_id AND m.summary = d.repair) maintenance_id,
           d.occurred_at, d.category, d.severity, d.description, d.status, d.estimated_cost
    FROM (
        SELECT 'TN-3312' registration, NULL repair, TIMESTAMP '2026-05-12 16:30:00' occurred_at, 'TYRE' category, 'LOW' severity, 'Punctured front tyre, replaced with the spare wheel.' description, 'CLOSED' status, 95.000 estimated_cost FROM dual UNION ALL
        SELECT 'TN-9978', NULL, TIMESTAMP '2026-08-03 14:05:00', 'BREAKDOWN', 'CRITICAL', 'Engine failure during a rental. Vehicle towed and retired.', 'CLOSED', 2100.000 FROM dual UNION ALL
        SELECT 'TN-2201', 'Rear bumper replacement', TIMESTAMP '2026-10-11 19:20:00', 'COLLISION', 'MEDIUM', 'Rear bumper damaged in a car park.', 'RESOLVED', 390.000 FROM dual UNION ALL
        SELECT 'TN-1234', NULL, TIMESTAMP '2026-11-06 09:05:00', 'BODYWORK', 'LOW', 'Scratch on the rear left door, found when the car was returned.', 'OPEN', 120.000 FROM dual UNION ALL
        SELECT 'TN-4423', NULL, TIMESTAMP '2026-11-23 11:40:00', 'GLASS', 'MEDIUM', 'Stone chip on the windscreen.', 'INVESTIGATING', 310.000 FROM dual UNION ALL
        SELECT 'TN-5678', 'Gearbox replacement', TIMESTAMP '2026-12-03 08:50:00', 'BREAKDOWN', 'HIGH', 'Gearbox blocked in second gear.', 'INVESTIGATING', 1450.000 FROM dual UNION ALL
        SELECT 'TN-5534', 'Brake discs and pads', TIMESTAMP '2026-12-09 17:15:00', 'MECHANICAL', 'HIGH', 'Grinding noise and vibration when braking.', 'INVESTIGATING', 680.000 FROM dual
    ) d JOIN vehicle v ON v.registration_no = d.registration
) s ON (t.vehicle_id = s.vehicle_id AND t.occurred_at = s.occurred_at)
WHEN NOT MATCHED THEN INSERT (vehicle_id, maintenance_id, occurred_at, category, severity, description, status, estimated_cost)
VALUES (s.vehicle_id, s.maintenance_id, s.occurred_at, s.category, s.severity, s.description, s.status, s.estimated_cost);

COMMIT;
