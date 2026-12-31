# Albraa Berguiga — Customers

- Create and edit customer profiles: name, phone, e-mail, address, and licence number, country, and expiry date.
- Search name, phone, e-mail, and licence; filter by licence status, country, and active/archive state; sort the displayed columns.
- Refuse duplicate licence numbers, even when typed with different spaces, hyphens, or slashes.
- Warn about likely duplicate contacts (same phone, e-mail, or full name) and let staff confirm or go back.
- Alert staff about expired licences and licences that expire within 30 days.
- View a customer's reservations and rentals.
- Check whether a customer may start a rental on a given date; an expired licence or an archived customer blocks it.
- Delete a customer who has no reservations; archive one who has. The app says which will happen before you confirm. Archived customers leave the active list and can be restored from the Archived filter.
- Export the customer profile to PDF and print it.
- Show a QR code for every customer beside the list, in the edit form, and on the profile PDF, and save it as an image. It holds only an opaque reference such as `DRIVEFLOW|CUSTOMER|000012`.
- Show input errors under the field concerned; a rejected entry never closes the form.
- Connect to Oracle at startup, with a sidebar connect/disconnect control.

## Structure

| File | Role |
|---|---|
| `customerswidget`, `customerdialog` | Screens; contain no SQL |
| `customerservice` | Input checks, duplicate detection, licence rule |
| `customerrepository` | All SQL, with bound values |
| `customerprofile` | Profile page used for PDF and printing |

The Reservations module must apply the same rule as `CustomerService::validateLicence` before it starts a rental.
