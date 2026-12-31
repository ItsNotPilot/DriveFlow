# Mawada Numany — Reservations and Contracts

- Book a vehicle for a customer. The form shows at once whether the vehicle is free, whether the licence is valid, and the total price.
- Refuse a booking that overlaps another reservation or maintenance work. The return day is free for the next customer.
- Refuse archived customers, licences that expire before the rental starts, and vehicles that are archived or out of service.
- Calculate the price from the agreed daily rate and the number of days. The agreed rate stays the same if the vehicle's rate changes later.
- Follow each rental: pending, confirmed, active, completed. Cancel a pending or confirmed booking, which frees its dates.
- Check the licence and the vehicle again when the booking is confirmed and when the rental starts.
- Reschedule: everything can change while pending, the dates once confirmed, and the return date during the rental.
- Alert staff about vehicles not returned on time and bookings not started on the planned date.
- Search by reservation, customer, or vehicle; filter by status; sort every column.
- Export the contract to PDF and print it, for confirmed, active, and completed reservations.
- Show a QR code for every reservation and on the contract. It holds only a reference such as `DRIVEFLOW|RESERVATION|000012`.
- Show statistics by status, month, and vehicle.
- Reservations are never deleted, so the rental history stays complete.

## Structure

| File | Role |
|---|---|
| `reservationswidget`, `reservationdialog` | Screens; contain no SQL |
| `reservationservice` | Price, status, licence, and availability rules |
| `reservationrepository` | All SQL, with bound values |
| `contractdocument` | Contract page used for PDF and printing |
| `shared/recordpage` | Common page: heading, cards, filters, buttons, table |
| `transaction.h` | Rolls everything back unless the commit succeeds |

## How double booking is prevented

Saving a booking locks the row of the vehicle (`SELECT ... FOR UPDATE WAIT 5`), checks the dates, writes the reservation, then commits. A second user who saves at the same moment waits for the first one, then sees the new booking in the check. After five seconds the app explains that another user is working on the vehicle. The Maintenance module locks the same row.

The contract shows the customer number only. The name, licence, and signatures are written by hand on the printed copy.
