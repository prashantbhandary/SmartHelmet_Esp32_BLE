from bleak import BleakScanner
import asyncio
import sys

async def scan():
    try:
        print("Scanning for BLE devices...")
        print("Make sure Bluetooth is turned ON in Windows Settings")
        print("Scanning for 10 seconds...\n")
        
        devices = await BleakScanner.discover(timeout=10.0)
        
        if not devices:
            print("No devices found. Make sure:")
            print("  1. Bluetooth is enabled in Windows Settings")
            print("  2. BLE devices are nearby and advertising")
            print("  3. Try running this script as Administrator")
        else:
            print(f"\nFound {len(devices)} device(s):\n")
            for d in devices:
                print(f"Name: {d.name if d.name else 'Unknown'}")
                print(f"Address: {d.address}")
                print(f"RSSI: {d.rssi} dBm")
                print("-" * 50)
                
    except OSError as e:
        if "device is not ready" in str(e).lower():
            print("\n❌ ERROR: Bluetooth is not ready!")
            print("\nPlease check:")
            print("  1. Open Windows Settings > Bluetooth & devices")
            print("  2. Make sure Bluetooth toggle is ON")
            print("  3. Check Device Manager > Bluetooth")
            print("  4. Try restarting the Bluetooth service:")
            print("     - Run PowerShell as Administrator")
            print("     - Execute: Restart-Service bthserv")
            print("  5. Try running this script as Administrator")
        else:
            print(f"\n❌ ERROR: {e}")
        sys.exit(1)
    except Exception as e:
        print(f"\n❌ Unexpected error: {e}")
        sys.exit(1)

if __name__ == "__main__":
    asyncio.run(scan())
