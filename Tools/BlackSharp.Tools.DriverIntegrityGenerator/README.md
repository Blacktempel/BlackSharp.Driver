# BlackSharp.Tools.DriverIntegrityGenerator

`BlackSharp.Tools.DriverIntegrityGenerator` is a build-time tool that creates the
expected integrity hash for the embedded compressed HAWK driver.

## Features

- GZip driver-payload input
- Hash of the uncompressed driver payload
- Generated C# integrity source
- Deterministic hexadecimal output
- Unchanged-file detection
- Build-friendly exit codes

## Supported .NET versions

| .NET version | Support |
| --- | --- |
| .NET 10 | ✅ |

## Supported platforms

| Operating system | Support | Implementation |
| --- | --- | --- |
| Windows | ✅ | Managed .NET build tool |
| Linux | ✅ | Managed .NET build tool |
| Other | ✅ | Managed .NET build tool |

The tool itself is platform-neutral. Its generated source describes the embedded
HAWK driver payload used by `BlackSharp.Driver`.

## Usage

Pass the compressed driver payload, original driver source and generated C# output
path in that order.

```shell
dotnet run --project BlackSharp.Tools.DriverIntegrityGenerator.csproj -- \
  HAWK.sys.gz \
  HAWK.sys \
  EmbeddedDriverIntegrity.Generated.cs
```

| Exit code | Meaning |
| --- | --- |
| `0` | Source generated successfully |
| `1` | Generation failed |
| `2` | Invalid arguments |

The generated file is build output and must not be edited manually.
The managed driver build runs the generator when its inputs change or the
compressed payload or generated source is missing.
